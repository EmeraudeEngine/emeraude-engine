## Wheeled vehicle (physics overhaul bonus phase, design 2026-10-02)

Owner decisions 15 (`docs/physics-overhaul.md`): sphere-cast wheels, slip-curve tyres, a complete drive train, the wheels
solved in the solver. The model follows Jolt's `VehicleConstraint` / `WheeledVehicleController` (J. Rouwé, MIT) and
Bullet's `btRaycastVehicle` (zlib) as references — no code taken. Work item `physics-wheeled-vehicle`: closed 2026-12-21 (§ Known gaps).

### What a vehicle is
- A DYNAMIC rigid chassis (a Node with its collision model, mass and P3 inertia): it pitches, rolls, skids and overturns.
  Not a kinematic character.
- Wheels attached to it (chassis local): an attachment point (the top of the suspension travel), a suspension direction
  (down, −Y by default), a radius, the suspension's minimum / maximum length, its natural frequency (Hz) and damping
  ratio, the steering (a maximum angle; steered about the suspension axis), the brake and hand-brake torques, the wheel's
  inertia about its axle and its angular damping, its longitudinal and lateral friction curves.
- A drive train: an engine (maximum torque, a normalized torque curve over the RPM range, minimum / maximum RPM, inertia,
  angular damping), a gearbox (forward and reverse ratios, automatic shifting: up / down RPM, switch time, clutch
  strength), differentials (a left and a right wheel, a ratio, the left / right split, a limited-slip ratio, the share
  of the engine torque).
- Inputs: forward (−1…1, the throttle; negative: reverse), right (−1…1, the steering), brake (0…1), hand brake (0…1).
- **Ackermann steering** (`VehicleSettings::ackermann`, 0 to 1, 2026-10-29): 0, the default, turns every steering wheel by
  the same angle (parallel). 1 aims every steering wheel at ONE turn centre on the axle of the wheels that do not steer:
  the inner wheel takes the input's angle (up to its `maxSteerAngle`, then the inner wheel's lock), the outer one less
  (`cot δo − cot δi = track / wheelbase`); in between, a blend (PhysX 5's `PxVehicleAckermannParams` strength — model,
  no code). The geometry comes from the wheels themselves (`setup()`: ahead along `forward`, right along
  `forward × up`); without a non-steering wheel, or with a steering wheel less than 5 cm ahead of that axle, the
  steering stays parallel. `isValid()` refuses a factor outside [0, 1], and with a factor every `maxSteerAngle` must stay
  under 90° (a tangent of the lock). Measured (projet-alpha's city car, wheelbase 2.80 m, track 1.95 m; the outer front
  wheel's swept diameter): 30° parallel 14.2-15.1 m; 38° parallel 12.6 m at throttle 0.25 and the car HARDLY MOVED at
  0.12 (the two front wheels fighting each other); 38° Ackermann 12.6 m and the car moves; 45° Ackermann (outer 30.5°)
  11.2-11.4 m. Factor 0 changes nothing: the `collision-debug` bench, 49 stations (the four car stations included),
  1800 physics cycles, before / after identical to the bit.

### One physics step
1. **Wheel casts** (the scene, before the pairs): each wheel sweeps a sphere of its radius from its attachment along the
   suspension direction over its maximum length, against the ground triangles, the statics (meshes included) and the
   other bodies — never its own chassis. A hit gives the contact point, the normal, the ground body and the suspension
   length; no hit: the wheel hangs at its maximum length. A hit whose normal deviates more than
   `VehicleSettings::maxSlopeAngle` (80° by default, Jolt's `VehicleCollisionTester::mMaxSlopeAngle`) from the
   wheel's suspension up is ignored (2026-10-03): an overturned or capsized car's wheels touch nothing.
   The normal of a hit on the ground or on a mesh is the one the SURFACE carries at that point (2026-12-18,
   [`21-internal-edges.md`](21-internal-edges.md)): a wheel's sphere meeting the near edge of the next triangle of a
   flat road gets the road's normal, not a normal leaning back against the car — and the slope limit judges that
   final normal. Measured: `BenchCarStraight` stops 4.7 mm from where it did, `BenchCarTurn` is 8 cm away after 90 s.
2. **Drive train** (before the solver): the engine RPM from the driven wheels' spin through the differentials and the
   gear (clutch engaged), the automatic gearbox's decision, the engine torque from its curve × the throttle, split to the
   driven wheels by the differentials; the brake torques.
3. **Solver** (`SoftStepSolver`, with the contacts, every sub-step): for each wheel on the ground —
   - the SUSPENSION: a soft constraint along the contact normal (Box2D's soft-step formulation with the wheel's
     frequency and damping ratio), pushing only (a non-negative impulse), towards the rest length; a hard stop when
     compressed past the minimum length (the chassis' own contacts catch the rest);
   - the wheel's spin integrates its drive torque and its angular damping;
   - the LONGITUDINAL friction: the contact point's velocity along the wheel's forward direction (in the contact plane)
     driven to the wheel's surface speed ω·r; its impulse spins the wheel back (I·Δω = −r·λ), bounded by
     μ_long(slip ratio) × the suspension impulse;
   - the LATERAL friction: the contact point's side velocity driven to 0, bounded by μ_lat(slip angle) × the suspension
     impulse; both bounded together by the friction ELLIPSE on the curves' PEAKS (what the tyre gives at most). The
     slips and the coefficients are taken every sub-step, for the surface speed of the case solved (2026-10-31);
   - every μ above (the curves' values and their peaks) is multiplied by the grip of the surface the wheel touches
     (`ContactProperties::tyreGrip`, 1 by default: 2026-12-17, physics doc 20 § The tyre grip);
   - the BRAKE (2026-10-31): a braked wheel is first solved HELD still (the slip against a wheel that does not turn, the
     bodies alone along the rolling direction), kept only when the brake can give the angular impulse that holds it,
     the road's included: β' = β − I·ω + Δλ·r, |β'| ≤ T·h. Otherwise the wheel TURNS: the friction with its spin taking
     part, then the brake as a constraint driving the spin to 0, its accumulated angular impulse bounded by T·h (Box2D's
     wheel joint motor at speed 0) — a brake weaker than the road lets the wheel roll. Both impulses are warm-started
     over the sub-steps. A dynamic ground body takes the reactions.
4. **After the solver**: the wheels' spin and rotation angle, the engine RPM, the visual wheels (the component moves the
   nodes attached to it: suspension offset, steering, spin).

Slip ratio = (ω·r − v_long) / max(|v_long|, ε), ε = 1 mm/s (Jolt's); slip angle = atan2(v_lat, |v_long|) (degrees in the curves). A curve
is a piecewise-linear function (base `Math::PiecewiseLinear`).

### Determinism
The wheels are solved in the vehicle's creation order, its wheels in their declaration order; the casts keep the
earliest hit with the static world's ties broken as in step 4b.
Across machines: with the cascade built with emeraude-base's `EMERAUDE_PORTABLE_FLOATING_POINT` (Off by default, On in
the downstream testbed; 2026-12-17, `docs/physics-overhaul.md` decision 3: no FMA contraction — unconditional in the
base's flags since 2026-12-19 —, correctly rounded float trigonometry) every vehicle station of the bench is bit-identical on arm64 (Apple M6), x86-64 GCC and x86-64 MSVC over
its cycles. The slip angles and the Ackermann steering call `Math::arcTangent2()` / `tangent()` for that: MSVC's
`atan2f` alone made `BenchCarStraight` part from GCC in the first cycles (17.544 against 17.547 m/s at cycle 300; with
the option 17.546606935736595 m/s on the three OS).

### Use (2026-10-02)
- The chassis: a movable, collidable entity with its collision model, its mass and inertia set on the COMPONENT
  (`bodyPhysicalProperties()`), as every bench body.
- `Physics::VehicleSettings` (`src/Physics/Vehicle.hpp`): one `WheelSettings` per wheel (chassis-local attachment,
  radius, steering, brakes, …), `DifferentialSettings` naming the driven wheels by index, then
  `useDefaultCurvesAndRatios()` (Jolt's default engine curve, gear ratios and tyre curves) unless set by hand;
  `isValid()` refuses a wheel of zero radius, an inverted suspension range, a differential naming an absent wheel, a
  non-finite value.
- `Scenes::Component::Vehicle` (`src/Scenes/Component/Vehicle.hpp`) on the chassis: `controller().setup(settings)`;
  the inputs through `controller().setInput(forward, right, brake, handBrake)` (clamped, a non-finite one refused) or
  an input SCRIPT (`setInputScript()`: `ScriptedInput{fromCycle, forward, right, brake, handBrake}`, by physics cycle —
  a deterministic driver). The script is the AUTHORITY: since 2026-12-18 it is applied by `stepInputs(cycle)`, which the
  physics step calls (`Scene.physics.cpp`, step 1d) right before `wantsToMove()` / `prepareStep()`, so it overrides what
  any `setInput()` gave during that cycle's logic (a player's driver logic included); before, `processLogics()` applied
  it, and a logic running after the component could still overwrite it. `stepInputs()` also RECORDS the inputs the drive
  train uses when `startInputRecording()` armed it (run-length: one entry per change of one of the four floats, compared
  bitwise; at most `MaxRecordedInputs`, 216000 = one hour at 60 Hz, then `truncated`); `takeInputRecording()` returns and
  disarms it. The replay built on it: `docs/subsystems/scenes/28-physics-digest-and-replay.md`. Moving the script
  changed no bit of the physics bench (Linux, 53 stations × 5400 cycles, 0 differing sample).
- The visual wheels: a child node of the chassis per wheel, `attachWheelNode(index, node)`; the component sets its
  frame every cycle (attachment + suspension direction × length, the steering about the chassis' up, the spin about the
  axle, chassis-local X when the forward is −Z). Make it `setCollidable(false)`: the wheels are the vehicle's casts.
- A chassis is woken by a throttle or by a steering its wheels have not reached (`VehicleController::wantsToMove()`):
  a parked car steered shows its wheels turned, then sleeps again. Also by a road that goes away under its wheels (2026-12-31, `BenchCarOffBridge`):
  they are casts, no contact tells it ([`02-physics-specific-rules.md`](02-physics-specific-rules.md) § The places solids leave).
- What a consumer reads back: `forwardInput()` (the throttle), `brakeInput()` (the SERVICE brake as `setInput()` left
  it, never the hand brake — 2026-11-22, a vehicle's brake lights), `isHoldingAtStandstill()` (the hold aid has the
  service brakes — brake lights follow it too), `engineRPM()`, `gear()`, `clutch()`, and each
  wheel's state through `wheels()` (`steerAngle`: positive turns it left — a steering wheel follows it).

### Electronic aids (2026-10-31, the hold 2026-11-22; `VehicleSettings::aids`, off by default)
- **Traction control** (`tractionControl`): each driven wheel's drive torque at most `tractionGripShare` (0.8) of what
  its tyre transmits at its peak: μ_peak(longitudinal curve) × the surface's tyre grip (`WheelState::surfaceGrip`, the
  last step's, since 2026-12-17) × its load × its radius. **Anti-lock brakes**
  (`antiLockBrakes`): each wheel's SERVICE brake at most `brakeGripShare` (0.8) of the same, at a ground speed of
  `minimumSpeed` (1 m/s) or more (below it the car stops and holds); the hand brake is never capped (a hand-brake turn).
- **Hold at a standstill** (`holdAtStandstill`, 2026-11-22, owner decision: "an aid of the engine's vehicle"): without
  a drive input (`forwardInput()` exactly 0), once the chassis is slower than `holdSpeed` (0.5 m/s along its forward
  axis), the vehicle applies its own SERVICE brakes in full on every wheel and keeps them until a drive input comes.
  Not a cap like the two others: a brake nobody presses. It does not stop a vehicle that coasts faster than
  `holdSpeed` (down a slope it keeps rolling: the driver brakes, then the aid holds). **Why:** a stopped vehicle with
  its hand brake released stays only while its chassis sleeps; on a downstream testbed's 3° street, boarded with no
  key held, a steering tap woke it and it rolled 23.4 m in 10 s (4.7 m/s and accelerating); with the aid, 0.001 m
  over the same 10 s, asleep again (Linux, validation on, 0 VUID; the same binary, the aid's switch alone).
  Three OS (engine `ef3e5a2b`, MSVC and AppleClang Release and Debug 0 warning, 0 VUID): after the steering tap
  Windows reads 1.0 mm and macOS 2.2 mm (mostly sideways, the wheels steering), asleep again within a second; 0.000 m
  boarded with no key and after a stop on the hand brake, on the three.
- Both shares stay under the SLIDING torque (Jolt's curves: 1.0 / 1.2 = 0.83 of the peak): a wheel past its peak slip
  gets less from the road, so a drive above it runs away and a brake above it stays held.
- A CAP from the load, not a slip feedback: a 0.9 kg·m² wheel under 1250 N·m changes its spin by ~50 rad/s in one
  step; a factor driven by the last step's slip only chattered between 0 and full (measured: 0-100 km/h not reached,
  braking 0.2-0.5 g). The load is the last step's (`WheelState::load`): at the brake's onset after a hard launch the
  front's is low for one step (the ABS lets 0.1-0.6 g through for 0.1 s).
- `WheelState::tractionFactor` / `brakeFactor`: the share of the requested torque the wheel got (1: untouched).
- Measured on projet-alpha's CarConcept (1888 kg, 1250 N·m, all-wheel drive, μ 1.4, `city` straight, Linux, 0 VUID):
  0-100 km/h 2.88-2.90 s (wheelspin under 0.3 of slip; without the aids the wheels spun at a slip of 3-30 to the
  limiter), braking from 28 m/s over 40.6 m (~1.1 g) with no wheel held (without: the front wheels held from 0.1 s,
  0.73-0.8 g); shares at 0.7: 3.29 s and 44.7 m (0.25 s sampling).

### Console / MCP
- `getNodePhysics(name)` gains a `vehicle` object: `engineRPM`, `gear`, `clutch` and per wheel `contact`,
  `suspensionLength`, `angularVelocity`, `steerAngle`, `slipRatio`, `slipAngle`, the suspension / longitudinal /
  lateral impulses and the contact point; since 2026-10-31 `driveTorque`, `brakeTorque`, `longitudinalSpeed` (the
  ground speed at the contact), `load` (N) and the aids' `tractionFactor` / `brakeFactor`; since 2026-12-17
  `surfaceGrip` (the tyre grip of the surface under it, 1 off the ground).
- `setVehicleInput(name, forward, right, brake, handBrake)`.

### Measured (`collision-debug` ROW 9, z +62 to +85; Linux RTX 3070 Ti, 2026-10-02)
A 1500 kg box chassis (1.8 × 0.5 × 4 m), four 0.35 m wheels at (±0.8, −0.1, ±1.4), rear drive, front steering 30°,
rear hand brake, Jolt's defaults otherwise. 3 launches bit-identical on the 48 stations; the 45 older stations
bit-identical to the reference of decision 14 (the cars do not disturb them).

| Station | Inputs | Result |
|---|---|---|
| `BenchCarIdle` | none | settles on its suspension at y 0.8207 (0.371 m of suspension, 12.9 cm of sag), then SLEEPS (no drift) |
| `BenchCarStraight` | full throttle from cycle 60, full brake from cycle 300 | 2.1 / 6.5 / 10.8 / 14.85 m/s after 1 / 2 / 3 / 4 s, squatting 1.4°; stops in 2.33 s over 17.4 m (≈ 6.4 m/s², 0.65 g, the wheels locked) diving 2.2°; at rest straight, asleep. **Since 2026-10-31** (the ellipse on the peaks, the held / turning brake): 17.55 m/s at cycle 300 (the spinning rear tyres transmit their grip), stops at cycle 430 over 18.46 m (0.85 g, the wheels rolling), then holds |
| `BenchCarTurn` | half throttle, half steering to the RIGHT from cycle 60 | a steady circle to the right: 9.28 m/s, yaw rate −0.860 rad/s (R = v / ω = 10.8 m), the body rolled 7.5° OUTWARDS; the mirror of the left turn measured before the sign fix (+0.860, the same speed and roll). **Since 2026-10-31**: 9.47 m/s, −0.832 rad/s, R 11.4 m, roll 7.6° |
| `BenchCarLowGrip` (2026-12-17, z 74) | BenchCarStraight's script, on a 30 × 4 m static slab whose surface gives `tyreGrip` 0.3 | its wheels read `surfaceGrip` 0.3 (the straight car's 1); 5.51 m/s at cycle 300 (0.314 of the straight car's 17.55), stops at cycle 413 over 5.19 m (0.298 g: the curve's sliding μ 1.0 × 0.3), straight (yaw −0.17°), asleep on the slab |
| `BenchCarFlipped` (2026-10-03) | none; built turned 180° about its forward | falls on its roof and rests at y 0.25 (up (0, −1, 0)), its four wheels in the air (`contact` false, suspension 0.5). Without `maxSlopeAngle`: two wheels in contact at a suspension length of 0 (their casts start inside the ground); the CarConcept on its roof reported all four (macOS) |

The visuals were checked on screenshots: the wheels on the ground at the idle sag, the spokes left at their spin
angles after the straight run, the front wheels of the parked car steered (`setVehicleInput(…, 0, 1, 0, 0)`: both at
−0.524 rad, under the chassis' edges). Demos without vehicles: unchanged (8 demos, 0 NaN, 0 VUID, clean exits).

### Driven by a player (projet-alpha, 2026-10-02)
projet-alpha's citadel parks this car on its plain (`Actor::Car`, its hand brake pulled); E boards it, the movement keys
drive it, a chase camera follows it (projet-alpha `docs/subsystems/actor/07-7-driving.md`): 13.5 m/s after 5 s uphill,
a right turn at 14 m/s, braking then reversing, stepping out; 0 VUID with validation.

### Validated (2026-10-02)
macOS M2 and Windows (RTX 3060 + AMD iGPU), base `1e3728f`, engine `9360d863` (+ `1ab2bbb9` on Windows: the
`VehicleSettings` export), alpha `89595b75`: 0 warning; 2301 base tests + 3 skipped (4/4 `MathPiecewiseLinear`);
bench 2 runs × 48 stations at 0 differing on each OS (Windows NVIDIA = AMD), the 45 older bit-identical to the
decision-14 runs; collision-debug with validation 0 VUID. The cars across OS (each bit-identical run to run):
CarStraight 14.92 / 14.967 / 14.909 m/s at cycle 300 and a stop at cycle 438 / 437 / 437 (Linux / macOS / Windows);
CarTurn equal to the third decimal (9.28 m/s, −0.860 rad/s). The small cross-OS gap is probably the math library
(`cos`, `sin`, `atan2`, `exp` may differ by an ulp between the C libraries; NOT proven) amplified by the wheelspin;
cross-OS bit identity was never a requirement, only run to run. The brake fix (engine `dac34dc0`, alpha `2402cd78`)
was accepted on macOS and Windows the same day (the 3 cars changed only; citadel driving works). Their citadel car
parked at different heights because citadel's seeded TERRAIN differed per OS (std's random facilities), fixed by base
`PortableRandom` (base `docs/subsystems/source-tree/23-portable-random.md`).

The wheel model fix, the explicit centre of mass and the aids (engine `c7aaa843`, alpha `e0a7c3d8`, 2026-11-01) were
accepted on the three OS: 0 warning (Windows Release and Debug /W4 /WX, macOS `-Wdocumentation -Werror` on 178 TUs);
bench 2 runs × 49 stations at 0 differing samples on each OS. The cars: `BenchCarStraight` 17.55 / 17.60 / 17.54 m/s at
cycle 300, stopped at cycle 430 on all three over 18.46 / 18.57 / 18.45 m (Linux / macOS / Windows), then a pitch
rebound of ~0.13 m/s around cycle 438 settling 3-3.5 cm back before it sleeps (the same rebound existed before the fix,
6.5 cm forward); `BenchCarTurn` 9.47 m/s and −0.832 rad/s on all three; `BenchCarIdle` at rest y 0.8208, asleep. The
CarConcept in `city`: 0-100 km/h 2.86-2.93 s, braking from 28 m/s over 40.3-40.6 m with no wheel held, parked and
asleep (projet-alpha `docs/subsystems/actor/07-7-driving.md`). 0 `VUID-`.

The slope limit (`maxSlopeAngle`, engine `dccc0329`, alpha `dd61f85a`, 2026-10-03) was accepted on the three OS:
bench 49 stations, the 48 older identical in full state run against run (Windows NVIDIA = AMD on all 49);
`BenchCarFlipped` rests on its roof at y 0.250 with its four wheels out of contact (suspension 0.5) on Linux, macOS
and Windows; 0 `VUID-`.

The tyre grip (engine `08e8223a`, alpha `df604ec2`, 2026-12-17; physics doc 20 § The tyre grip) was accepted on the
three OS: 0 warning (MSVC Release and Debug, AppleClang Release); on each OS the 52 older stations identical to the bit
to a build of the heads before it. `BenchCarLowGrip` 5.508 m/s at cycle 300 and 5.17 m of braking on the three;
`BenchCarStraight` 17.547 / 17.600 / 17.544 m/s (Linux / macOS / Windows), braking 18.42 / 18.54 / 18.42 m — macOS and
Windows rock once at the stop and sleep at cycle 480. Bit for bit, macOS differs from Linux on 42 of 53 stations and
Windows (MSVC) on 7 (runs `2026-12-17-apple-m6-tyre-grip-validation`, `2026-12-17-rtx-3500-ada-tyre-grip-validation`):
the comparison across OS was then on outcomes, never on bits. HISTORY since the same day: with emeraude-base's
correctly rounded trigonometry and `EMERAUDE_PORTABLE_FLOATING_POINT`, the bench — the cars included — is
bit-identical on the three OS (run `2026-12-17-multi-correctly-rounded-trig-port-validation`; again on 2026-12-18,
runs `2026-12-18-multi-overflow-and-character-velocity-three-os` and `2026-12-18-multi-internal-edges-three-os`): a
difference across OS is now a finding.

### Known gaps (2026-12-21, the item `physics-wheeled-vehicle` closed)

V1 to V4, the bench ROW 9, the brake fix and the slope limit are validated on the three OS (§ Validated). Owner decision
2026-12-20 ("Fermer les deux"): the stations the owner had put "after" are not a defect, so they live here — a ramp, a
bump, a car meeting a dynamic body. The overturn case exists (`BenchCarFlipped`).

### ⚠️ Traps and limits
- **The suspension is solved like a contact's separation**: `prepareWheels()` keeps an ADJUSTED length (the cast
  length minus the anchors' current offset along the normal) and every sub-step measures it against the moved anchors.
  Without the adjustment the spring saw the full anchor offset (0.95 m) as a compression and launched the chassis.
- **The gearbox shifts on the GROUND speed, the clutch closed**: shifting on the wheels' spin made it cycle 1-2-1 under
  wheelspin. The bench car spins its rear wheels in first gear at full throttle (Jolt's 500 N·m through 2.66 × 3.42
  exceeds the rear tyres' grip): it stays in first until 16 m/s. Realistic for the gearing; the traction control is
  optional (`VehicleSettings::aids`, off on the bench).
- **A braked wheel must be solved INSIDE the solve** (found in citadel, 2026-10-02): applied once per sub-step before
  the friction, the brake stopped the wheel, then the friction impulse (its effective mass mostly the light wheel's,
  ≈ 7 kg) spun it back up every iteration: a parked car with its hand brake pulled crept down a 6° slope at 0.24 m/s
  for good. With the lock and the surplus impulse it holds (3 cm while dropping onto its suspension, then asleep).
  A brake as a pure spin constraint after the friction (2026-10-31, first attempt) crept again (city's parked car,
  63 mm/s): the held solve (the bodies alone) must stay.
- **The lock test must include the road** (2026-10-31): the lock was `T > |ω| · I / h`, the wheel's own spin alone.
  Once stopped (ω = 0, a threshold of 0) any brake torque locked it again every sub-step: a wheel NEVER rolled again
  while the pedal was pressed, whatever the road's torque — no anti-lock brakes possible. The held case is now kept only
  while |β − I·ω + Δλ·r| ≤ T·h.
- **The friction ellipse goes on the curves' PEAKS** (2026-10-31): on the slip-dependent bounds, the lateral one is tiny
  at a small slip angle (μ 0.33 at 0.7° on Jolt's curve); the lateral impulse saturated it and the ellipse cut the
  rolling friction to ~0.7 of its bound — a spinning tyre transmitted 0.82 × its load instead of 1.17, a braked wheel
  stayed held by a brake weaker than the road. And the coefficients were taken once at the step's start: a light wheel
  crosses its whole curve within a step.
- **The slip floor is 1 mm/s, not 0.5 m/s**: under the floor the slip ratio is measured against it, so a 0.5 m/s floor
  made a creep of a few mm/s a tiny slip, a tiny grip (the curves start at (0, 0)) — the same creep.
- **A chassis on its wheels is not `grounded`** (`groundedSource` None): the wheels hold it, not its own contacts. A
  game reads the wheels' `contact` (the console's `vehicle.wheels[].contact`).
- **Steering sign**: `WheelState::steerAngle` is right-handed about the suspension's up, so POSITIVE turns LEFT (the
  forward −Z towards −X) and a RIGHT input gives a negative angle (`VehicleController::targetSteerAngle()`). The first
  version mapped `right` straight to the angle: `right = +0.5` turned the bench car LEFT.
- **A wheel node is oriented first, placed last**: `CartesianFrame::rotate(angle, axis, false)` (parent space) also turns
  the frame's POSITION about the parent's origin; placed before the steering, a steered wheel swung 0.7 m sideways
  about the chassis centre.
- **The 100 m scene boundary is a wall**: the bench's first right-turn circle (from z 80) met it at z ≈ 100 and the car
  rolled over. A station's whole path must stay inside the boundary.
- **A wheel took the ground for a road from any orientation** (macOS peer, citadel, 2026-10-03): the ground cast only
  checked that the triangle faced world up. On its roof, a car's wheel casts start INSIDE the ground (`startedInside`,
  the normal is the separating direction, world up). The car reported its wheels in contact, and the suspension pushed
  along the body's up, which then pointed down. Fixed by `maxSlopeAngle`, on the ground triangles, the static meshes
  (per triangle, before the earliest one is kept) and the other solids.
- The wheels do not cast against their own chassis, and a non-collidable wheel node is never a solid.
- **The wheel nodes vanished far from the spawn** (owner, 2026-10-02): child, non-collidable nodes were never refiled in
  the rendering octree of that time. Fixed in the scene's node crawl, then for good by the draw table, which files nothing (engine `docs/caution-points.md`, "a child / non-collidable node
  stayed in its first rendering sector").
