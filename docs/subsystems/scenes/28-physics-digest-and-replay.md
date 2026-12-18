## The per-cycle physics digest and the replay file (2026-12-18)

A scene can PROVE that two runs computed the same physics: one 64-bit digest per physics cycle over every body
(`Scenes::PhysicsDigest`), and a replay file that carries a vehicle's inputs and those digests
(`Scenes::Replay`). Replaying the file drives the vehicle with the recorded inputs and compares the digests cycle by
cycle: the first differing cycle is the answer. The owner's goal (2026-12-17): the same world, bit for bit, on Linux,
Windows and macOS, the first of the "known Unreal Engine 5 / Unity defects are targets" (`docs/agents/05-3-core-axioms.md`
§ Benchmark).

**Where it stands against the references.** Unreal Engine 5's replay (`DemoNetDriver`) records the replicated STATE,
not the inputs, and Chaos promises no cross-platform determinism; Unity Physics (DOTS) is deterministic on one
architecture only, PhysX not at all. Cross-platform lockstep in those ecosystems is Photon Quantum's, on fixed point.
Here: an input replay in IEEE float, proven per cycle, with emeraude-base's `EMERAUDE_PORTABLE_FLOATING_POINT`
(`docs/physics-system.md` § The same bits on every OS). Proven on the three OS (2026-12-18): one file recorded on
Linux replays to the same digests, every cycle, on Windows (MSVC) and macOS (arm64) — § Measurements.

### The digest — `Scenes/PhysicsDigest.hpp`

- Owned by each `Scene` (`Scene::physicsDigest()`), sampled by `Scene::processLogics()` right after the physics step and
  the `PhysicsRecorder`, with the cycle being completed (before `m_cycle` moves on).
- What enters: every body of the physics step's list (`m_physicsBodyEntities`) — its name, then the BIT PATTERNS
  (little-endian words) of its position, its upward and backward vectors, its linear and angular velocities, and its
  sleeping flag, through FNV-1a 64. The per-body values are mixed (the splitmix64 finalizer) and SUMMED: the digest
  does not depend on the list's order (an iteration order is not a physics difference; a body's state is).
- `start(firstCycle)` arms it and reserves `MaxCycles` (216000, one hour at 60 Hz: the logic thread never allocates);
  past it the recording is `truncated`. `take()` returns `Recording{digests, firstCycle, truncated}` and disarms;
  `stop()` disarms. `start()` / `take()` from any thread (a mutex); `sample()` on the logic thread. Idle cost: one atomic
  load per cycle. The static `digest(span)` computes one cycle's value (tests).
- ⚠️ It covers what the physics simulates: a node moved by an animation or a script without a body is not in it.
- ⚠️ It hashes what a body's velocity HOLDS: changing that meaning changes the digests, with the same physics. Since
  2026-12-18 a kinematic character's velocity mirrors its motion (`docs/subsystems/physics/17-kinematic-character.md`
  § The node's velocity): a file recorded before it diverges on the cycles where a character moves — the reference
  city on scene cycles 0 to 9 (its revenants are created 0.1 m above the road and fall), bit-identical from cycle 10
  to the end (run `2026-12-18-rtx-3070-ti-physics-overflow-and-character-velocity`). The verdict line then says
  "diverges from scene cycle 0": record a new file after such a change, never compare across it.

### The vehicle's inputs

`Component::Vehicle::stepInputs(cycle)`, called by the physics step before `wantsToMove()`: the input script is applied
there (it is the authority), then the inputs the drive train uses are recorded when `startInputRecording()` armed it.
Details: `docs/subsystems/physics/19-wheeled-vehicle.md` (the inputs paragraph).

### The replay file — `Scenes/Replay.hpp`

- JSON, `"format": "emeraude-replay"`, `"version": 1`: `application`, `scene`, `options` (the strings that rebuild the
  same scene, the consumer's), `vehicle` (the chassis node's name), `inputs` (`firstCycle`, `endCycle`, `truncated`,
  `entries`: `[cycle, forward, right, brake, handBrake]`), `digests` (`firstCycle`, `truncated`, `values`: 16 hexadecimal
  digits each, 8 per line).
- Every float is a STRING holding its shortest round-trip decimal (`Base::String::floatToShortestString()` /
  `parseFloat()`, locale-independent): a JSON number would go through a `double` and the reader's parser.
- `write(record, path, error)` (hand-written text, `Base::IO::filePutContents()`); `read(path, error)` is a TRUST
  BOUNDARY: at most `MaxFileBytes` (64 MiB), the format and the version, every field of its type, the entries strictly
  increasing inside `[firstCycle, endCycle)`, at most the recordings' caps, 16 hexadecimal digits per digest; a refusal
  names the field. `compare(a, b)` gives `Comparison{commonCycles, firstDifferingCycle}`.
- Verified on Linux (2026-12-18) with hostile files loaded through the downstream testbed: truncated (`is not a JSON
  object`), version 99, a digest holding a `z`, entries out of order, options naming another replay — each refused with
  its reason, nothing loaded.

### How a consumer arms it — the trap that cost a run

Both runs must START from the same state: arm everything before the scene's FIRST cycle — the digest (`start(0)`), the
vehicle's script and recording, and every actor in its starting state (a player already at the wheel). ⚠️ A change made
on the consumer's first logic cycle lands on scene cycle 1 or 2, depending on the run: the scene is enabled, and ticks,
before its consumer's own logic starts. Measured (2026-12-18): with the player seated on that first logic cycle, one
replay in four seated at cycle 1 instead of 2 and its digest differed at cycle 1 only. Seated before the scene runs
(the consumer's last build hook), four replays in four were identical. A camera cut made then is honoured at the
scene's first `enable()` (the pending cut, `docs/subsystems/graphics/13-12-post-processing-effects/23-background-photometric-contract-the-sky-is-a-light-source-au.md` § Camera cut).

The reference consumer is a downstream testbed's city (`record=true` writes the file when the demo is unloaded;
`replay=<file>` alone rebuilds the city from the file's options, replays and gives the verdict).

### Measurements

Run `docs/rundb/2026-12-18-rtx-3070-ti-city-replay-determinism.md` (Linux x86-64, GCC, the portable option On):
a 17 s drive recorded (accelerator, boost, both turns, brake): four replays identical on all 1047 cycles; one steering
input moved by ONE ulp at cycle 490: the replay diverges at cycle 490 exactly.

Run `docs/rundb/2026-12-18-multi-city-replay-three-os.md` (the same heads on the three machines, the portable option
On): one 16 s drive recorded on Linux x86-64 (GCC) replayed on Windows x86-64 (MSVC 14.44) and on macOS arm64
(AppleClang) — `the same physics digests on all 983 common cycles` on both; the files the replays wrote equal each
other further: 1448 cycles on the three, 1847 between Windows and macOS. Not run on AMD hardware.

Run `docs/rundb/2026-12-18-multi-overflow-and-character-velocity-three-os.md` (the heads AFTER a kinematic character's
node got its mirrored velocity, which the digest hashes — the file above no longer compares, it diverges at cycle 0): a
new reference of the same drive, recorded on Linux, replays to `the same physics digests on all 985 common cycles` on
Windows and on macOS; the replays' own files equal each other on 1446 cycles on the three, 1807 between Windows and
macOS.
