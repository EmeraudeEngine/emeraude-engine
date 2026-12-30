## A character looks at something (owner decisions, 2026-12-30)

The head of a skinned character, its neck and its back turn toward a place of the world, over whatever its clips do. The correction is the base's (`Animation/GazeTurner.hpp`, its
source-tree doc 49: what it does, the limits, the traps); this page is what the engine adds.

### The file

The key `Gaze` of the skeleton's description ([`11-feet-on-the-ground.md`](11-feet-on-the-ground.md) § The file): a list from the back to the head (owner: "Une liste, limites par joint").

```json
"Gaze": [
	{ "Joint": "Spine2", "Turn": 12, "Tilt": 6 },
	{ "Joint": "Neck", "Turn": 25, "Tilt": 15 },
	{ "Joint": "Head", "Turn": 45, "Tilt": 25 }
]
```

- `Turn` to each side, `Tilt` upward and downward, in degrees, both over 0. Together, at most 140 and 70. Each joint takes a share in proportion to its limit.
- The last one is the head: it is what points at the target. Eight joints at most, each hanging from the one before.
- Refused with a trace: a missing or unknown key, a limit out of range, a joint the skeleton does not have, that does not hang from the one before, or that carries a leg.

### The orders

| Call, on `SkeletalAnimator` | Effect |
|---|---|
| `lookAt(place, fade)` | the head goes to a place of the world, in metres, and stays on it. Given again at every cycle for something that moves |
| `lookAhead(fade)` | the head goes back to the clips |
| `hasGaze()`, `gazeTurner()` | whether the file tells how the head turns; what it does now |

- `lookAt()` answers false for a place or a fade that is not finite, and for a skeleton without `Gaze`: nothing changes.
- **When**: with the feet, after the logic of the cycle, on the pose that will be drawn (doc 02 § The moment of the pose). The feet first: they lower the pelvis.
- A character made of several skinned meshes gets the order on each of its animators.
- What it holds in its hands and on its head follows: a joint is read after the correction (scenes doc 31).

### Reading it

`Visual.getAnimationState(entity, component)` gives `gaze`: `applied` (0 to 1), `watching` (false once the target is given up), `degreesToTheLeft` and `degreesUp`, how far
the head is turned from its clip. Null without a `Gaze` in the file.

### Verified on 2026-12-30 (Linux, RTX 3070 Ti, window-less, validation layer loaded, 0 `VUID-`)

Run [`2026-12-30-rtx-3070-ti-gaze`](../../rundb/2026-12-30-rtx-3070-ti-gaze.md).

- `animation-debug model=gaze`, the direction of the head at each of 2340 cycles, beside a character who plays the same clips without a target: median 0.44° per cycle for 1.09, 99 % under
  5.7° for 9.2. The correction adds no jolt of its own.
- `game-logic`, a barrel dropped on a paladin who fights the player: he strikes eight times without leaving the player, `impact_1` gives the head back to the clip (`watching` false,
  0.74 then 0.06 applied), it is on the player again once the reaction is over.
- `citadel`: the guards watch the player from 8 m and let go of them past 9 m; nothing when they are in their back; let go when another paladin hides the player, found again
  when he steps aside.
- ⚠️ The worst one, 12.0° in one cycle, was the clip's: the rest clip of that character ended 6.4° away from its start, and a head at its limit goes with the back. The loader closes
  such a clip since that day (`LoaderOptions::loopingClipNames`, [scenes-loaders doc 02](../scenes-loaders/02-architecture.md)).

- ⚠️ **A clip that turns the hips away** (found by a check of the captures, 2026-12-30): `idle_1` of the paladin turns his pelvis 90° to his right, then comes back.
  With the ball at 70° to his left, the head left it for the clip: 176.7° off at the worst cycle, 57 cycles of 1700 over 75° off, a jolt of 6.43° in one cycle. The
  limits are counted from the hips, and what lay between 140 and 170° from them was given up without a word. Now the head stays at its limit on the side of the
  ball: 71.5° off at the worst cycle (he cannot turn further), none over 75°, 1.73° at most in one cycle (base source-tree doc 49; run
  [`2026-12-30-rtx-3070-ti-gaze-hips-turned-away`](../../rundb/2026-12-30-rtx-3070-ti-gaze-hips-turned-away.md)).

### Cost

`GazeTurner::turn()` alone, 65 joints, four of which turn: 0.49 µs per character and per cycle (median of 9 series of 200 000, 0.485 to 0.84; i9-14900K, GCC Release, one core busy
with an analyser). 64 characters: 31 µs of a cycle of 16.7 ms, a twentieth of their feet. A character of four meshes pays four times.

### Limits

- The eyes do not turn, and nothing looks at what it passes by itself: the application says at what.
