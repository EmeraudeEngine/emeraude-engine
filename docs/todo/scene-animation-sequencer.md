---
id: scene-animation-sequencer
title: Scene animation sequencer — entities on a timeline, values on channels
status: parked
priority: low
scope: Animations
opened: unknown
tags: [animation, scene, tooling]
---

# Scene animation sequencer — entities on a timeline, values on channels

**Parked by the owner, 2026-12-27**: an idea, not a defect and not urgent; set aside so that the board shows the work in progress. Taken up on their word.

## Why

**Owner intent (recorded 2026-08-26):** general, scripted, scene-wide animation — pick entities
on a **timeline**, set values on their animatable elements, and drive the whole scene from those
**channels**. A cutscene mechanism owned by the runtime, not hand-written code per demo.

Confirmed on 2026-12-27: like a video editor's timeline (Premiere), to make animations and clips, play them and loop them.
**An editing interface is not required**: the engine's sequencer is complete without one. A page that shows it is a possible
extra of projet-alpha (its item `sequencer-html-page`).

Unreal Engine 5 (Sequencer) and Unity (Timeline) both have it, with tracks for the characters' animations, the sounds, the
camera cuts and the events. The engine is BELOW them.

## What exists (read in the code, 2026-12-27)

- `Animations::Sequence`: keyed values over a duration for ONE property of ONE object (linear, cosine or cubic interpolation;
  play, pause, a repeat count or an endless loop, `setCurrentTime()`), attached by `AnimatableInterface::addAnimation()`. Each
  one has its own clock, and it is written in C++ only.
- Properties already animatable (their `AnimationID`): the nodes' and static entities' coordinates, the camera (focal length, focus,
  aperture, exposure compensation), the lights, the particle emitters, the sound emitters, the modifiers, the clouds, the flames.
- `SkeletalAnimator::evaluate(time)`: its "timeline mode", posed by an outside clock.

## What remains

- [ ] The channel model (an entity + one of its animatable properties + keyed values over time),
  its interpolation and its evaluation per frame.
- [ ] The timeline that owns the channels, plays, seeks and loops: ONE clock for every object it drives.
- [ ] The clip: a reusable block laid on a track, shifted, trimmed, repeated.
- [ ] Beyond the properties: a character's animation clip, a sound, a camera cut, an event sent to the application.
- [ ] How a sequence is authored and stored (a scene JSON is the natural home — see
  `json-resource-describes-subresources.md`).

## The first use: a scene that lives (owner, 2026-12-27)

A windmill whose sails turn, and everything else that must keep moving in the scene, in a general and global way: the
animation belongs to the SCENE, not to each object's code. So the first version:

- starts with the scene and loops without end, with nothing to write per object in C++;
- drives many objects at once, each with its own period and its own phase (ten windmills do not turn in step): a clip loops on
  its own length, not on the timeline's;
- needs only the node and entity coordinates, the lights and the sounds, already animatable.

**No physics to simulate it** (owner, same day): a plain, linear animation, which spares an elaborate physics or an automatic
world. The aim is to bring a place to life, a city for example. The bench is projet-alpha's `city`:

- its traffic signals, today a cycle written by hand in the demo (a periodic action), as a sequence;
- machines and signs that turn or blink, cranes, a windmill;
- vehicles that follow a closed route (a tram, a boat): a position AND a heading along a curve, at a constant speed.

**The contract: basic animation, blind to the rest** (owner, same day): the sequencer takes no account at all of the player nor
of anything computed in real time. The state of what it drives depends on the TIME only:

- it reads no player, no physics, no other entity, no sensor; nothing the game computes changes a value or stops a track;
- the same time always gives the same state, so a seek, a loop and a replay are exact;
- the game may only command it from outside: play, pause, seek, loop;
- an animated car does not brake for the player. What must react is an actor, never a track.

## The second use: short clips between two parts of a game (owner, 2026-12-27)

Small animated sequences between the player's levels, drawn by the engine in real time. Same timeline, same contract; what they
add to the first use:

- a camera track, with cuts from one camera to another;
- the characters' clips (`SkeletalAnimator::evaluate()`) and the sounds, placed on the timeline;
- played ONCE, then the sequence tells the application it is over (the engine's Observer / Observable): the next part starts;
- skippable by the player: the game stops it, and the end is announced the same way.

The player's controls and camera during the sequence are the application's matter, not the sequencer's.

## Relation to `animatable-properties-coverage`

A channel can only address a property an entity actually exposes. That item blocked this one until 2026-12-27; the properties
listed above are enough for a first version, and the coverage grows beside it. What the first version does need from it is
the way to ask an object for its animatable properties by name.

## ⚠️ Traps

**`Scenes::Component::NodeAnimation` (Aug 2026) does NOT solve this, and is not a starting point
for it.** It plays the TRS clips an IMPORTED ASSET ships with — a glTF rotating a bezel — over the
node hierarchy the loader built, addressing its targets by the clip's own `targetIndex`. It is
asset playback, not scene authoring: no timeline, no seek, no arbitrary property, no cross-entity
channels. Treat it as a second consumer of `Base::Animation::AnimationClip`, alongside
`SkeletalAnimator`, and nothing more.

⚠️ It deliberately bypasses `Animations::AnimatableInterface` — that map is keyed by animation ID
(one animation per object, no clip selection) while one imported clip drives many nodes. **The
sequencer will need `AnimatableInterface`'s successor to carry a clip/channel identity**, which is
to be settled with this item's channel model (or with `animatable-properties-coverage.md`, whichever comes first). Do not
conclude from `NodeAnimation` that the interface is unnecessary.

**A seek is not a play**: jumping to a time must give the same scene as playing up to it. Relative channels (the nodes'
`…Translation` ones) and events do not have that property by themselves.

**The sails of a windmill need an angle at a time.** The per-axis rotations of a node are increments per cycle: never a channel of the sequencer. The
angles (`LocalZAngle`…) and the orientations (`LocalRotation`…) are set since 2026-12-30 (animations doc 02 § *Turning a node or a static entity*):
seeking works with them. A full turn takes an angle: interpolated as orientations, 0° to 360° is no motion at all.

**Animated is not outside the physics**: an animated node with a collision model is a KINEMATIC body, it pushes what it meets
and carries what stands on it, but nothing stops it. Say per object whether it collides. A loop that jumps back to its start teleports the body, and
the physics reads that jump as a speed: a route is closed, or the object is hidden at the jump.

**The number of objects**: one entity per animated object, evaluated at every logic cycle. The props of a city are drawn
instanced by region (`Component::MultipleVisuals`), and an instance is not an entity: to measure with hundreds of objects,
and objects far from the camera can be evaluated less often (the state depends on the time only: nothing is lost by it).

**Time is counted in logic cycles** and derived from them, never accumulated (`Sequence::m_elapsedCycles`).
