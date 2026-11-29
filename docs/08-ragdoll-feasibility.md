# M7a — ragdoll feasibility spike

## Decision

**No-go for production integration or enabling M7b now.** Both paths can run a
simple isolated articulated drop on one Linux host, but neither demonstrates the
required engine contact adapter, skeleton and gameplay ownership, device budgets,
game-platform integration or license clearance. Keep stock animations. This is an M7a
investigation, not a claim that all exit criteria or the M7 acceptance are met.
No GTA IV assets or code are used. Nothing in this experiment runs in the game.

A bespoke solver would add no dependency and this very limited one is cheap,
but needs substantial new collision, rotational-joint and stability work. Bullet
3.25 has rigid bodies, constraints, collision and infrastructure, but adds a
large cross-build and integration/maintenance surface; a separate Bullet world
does not automatically understand reVC geometry. The measurements are not a
fair like-for-like ranking of ragdoll solvers. Do not choose either on this
benchmark alone; investigate an engine contact bridge and target-device budgets
before selecting a production approach.

## Prototype and results

`tests/ragdoll_spike/spike.cpp` is a standalone C++11 executable, compiled twice:
custom position-based distance constraints and Bullet rigid spheres connected by
point-to-point joints. Five equal-mass spheres in a chain start about 2 units
above a static plane; radius 0.12, nominal link length 0.5, gravity 9.81, ten
solver iterations. No dynamic-dynamic contact (including self-contact); groups
are separated. Bodies never sleep. A second case adds initial velocity (5, 0,
-12) units/s. Each run simulates 10 seconds with a constant step at 30, 60 or
120 Hz. In the first experiment these are **solver step rates, not render FPS**.
A separate optional scheduler experiment is described below. No interpolation,
impulse cap, real skeleton, joint limits,
vehicle, obstacle, engine geometry or pose mapping is implemented.

Custom uses point masses, distance projection and a floor clamp; Bullet uses
rotating rigid bodies, its broadphase and a discrete plane contact. The custom
clamp conceals penetration and can erase energy, not prove collision quality.
Their friction, damping, joints and energy behavior are different. Max joint
error is distance-rest error for custom versus separation of Bullet's two joint
anchors; initial alternating heights mean Bullet starts with a 0.05-unit anchor
mismatch. These errors and timings cannot establish equivalence, visual quality,
energy conservation, or a production budget. Max floor penetration is sampled
at step boundaries. Tests fail for non-finite positions or either error >= 0.25;
these are gross sanity limits, **not acceptance thresholds**. Bullet's 30 Hz
impact intentionally fails that check. No CCD was enabled.

Host: Linux x86-64, Intel Xeon 2.60 GHz (2 vCPUs available), GCC 12.2,
CMake 3.31.6, Release Bullet with default single precision, custom and harness
`-O2`, Bullet 3.25 commit `2c204c49e56ed15ec5fcfa71d199ab6d6570b3f5`.
The direct-step performance runs used the original direct-loop harness at
commit `ce80f11` (before the subsequent scheduler was added). Wall-clock step
timing includes metric collection, excludes setup/destruction;
results are one shared virtual host, not a controlled benchmark. Error units
are prototype length units. One run per rate/case:

| Case | Hz | Custom max joint / floor | Bullet max joint / floor |
|---|---:|---:|---:|
| drop | 30 | 0.000097 / 0 | 0.040011 / 0.181965 |
| drop | 60 | 0.000074 / 0 | 0.042144 / 0.027632 |
| drop | 120 | 0.000052 / 0 | 0.040011 / 0.003895 |
| impact | 30 | 0.000102 / 0 | 0.040011 / 0.277887 |
| impact | 60 | 0.000453 / 0 | 0.040011 / 0.036516 |
| impact | 120 | 0.000084 / 0 | 0.040011 / 0.030109 |

All positions stayed finite in these runs. The high Bullet penetration at 30 Hz
shows the chosen discrete configuration is unsafe for this test; it is not a
claim that Bullet cannot be configured to avoid it. Contact sweeps/CCD,
substepping, rejection and failure fallback need their own investigation.

At 60 Hz, drop case, three samples per group count, ranges in microseconds per
step (includes sampling):

| Chains (bodies) | Custom | Bullet |
|---:|---:|---:|
| 1 (5) | 0.387–0.416 | 5.497–5.618 |
| 8 (40) | 2.350–2.461 | 43.430–47.267 |
| 32 (160) | 10.122–11.108 | 147.740–191.418 |

This excludes game queries, pose application, memory allocation at startup,
rendering and real world collision; no CPU, thermal, frame-time percentile or
memory budget is demonstrated. The Linux executables were 17 KiB custom and
934 KiB Bullet unstripped (`size` text+data+bss: 6,368 vs 788,247 bytes).
The Bullet static archives total about 4.1 MiB on disk (1.7 MiB Dynamics,
2.2 MiB Collision, 212 KiB LinearMath). These are toolchain-dependent standalone
figures, not incremental APK/NRO size or runtime memory, and include unused
archive objects. Runtime heap/peak RSS and target binary increments are unmeasured.
Repeated samples had the same displayed errors on this host, but neither
cross-platform nor cross-compiler determinism, replay determinism, nor event
ordering is established. The direct-step runs have no frame stalls or timestep accumulator.

## Bounded fixed-step scheduling experiment

The optional harness scheduler runs both solvers at 120 Hz with at most four
substeps per 30/60/120 Hz synthetic render frame. In an additional run, frame 3
is replaced by a 250 ms stall. It discards excess whole simulation steps after
the four-step cap (and keeps any fractional remainder); this is an explicit
experiment policy, **not a game integration or recommended final policy**.
The checks verify the number of steps, the cap and the dropped steps. At all
three frame rates without a stall the run executes 1,200 steps, drops none, and
reproduces the 120 Hz impact joint/floor errors above for both backends. With
the stall, it discards 26 steps (216.7 ms), executing 1,200/1,202/1,203 steps
at 30/60/120 Hz respectively, and the same displayed maxima remain. Bullet's
peak sampled penetration in this synthetic case decreases from 0.277887 at
unsubstepped 30 Hz to 0.030109 with 120 Hz substeps; this does not prove safe
contact in the game. Time loss means a 250 ms stall advances at most 33.3 ms
of physics on that frame and will visibly diverge from gameplay time unless
an integration policy resolves it. Pause, time scale, interpolation, recovery,
collision against moving geometry, very long/invalid frames, energy and actual
end-to-end frame-rate equivalence remain untested. The scheduler adds CPU cost
per rendered frame and is not a device budget measurement.

## Engine and platform audit

* `CPed::ProcessControl`, `ProcessEntityCollision`, `SetDie` and `SetDead`
  (`src/peds/Ped.cpp`) couple movement, state, damage and death callbacks.
  `CPhysical::ProcessControl`, collision and speed application
  (`src/entities/Physical.cpp`) already own the logical body's physics. A
  second world must not move the root or deliver collision/damage twice; which
  system owns the root and how events flow exactly once is unresolved.
* `CWorld::ProcessLineOfSight`, `ProcessVerticalLine`, and
  `TestSphereAgainstWorld` (`src/core/World.h`) are queries, not a demonstrated
  continuous swept articulated contact system. Translating static and streamed
  geometry, moving vehicles, hit response and collision layers is unresolved.
  A vertical ray or overlap alone cannot handle tunneling, walls and moving
  surfaces. Streaming lifetime and bounded contact costs need proof.
* `src/animation/Bones.h` supplies bone IDs, not a ragdoll mapping or a
  physics-to-animation blend. Foot IK is scoped during `CPed::Render`
  (`src/peds/PedIK.cpp`); a future ragdoll must explicitly yield/resume it.
  A generation-checked pool side table is a candidate for transient ownership,
  but invalidation, model changes, replay, deletion and save/load need tests.
  `VALIDATE_SIZE(CPed, 0x5F4)` prevents casually expanding the ped layout.
* Android uses Gradle/external CMake, arm64-v8a and armeabi-v7a; Switch uses
  devkitA64 CMake; desktop CI uses Conan/CMake and also MSVC/premake. No Bullet
  dependency is presently wired into these systems. The spike builds Bullet
  only on Linux in the recorded measurements. In [the standalone CI probe](https://github.com/leonvb/revc-android-port-evolved/actions/runs/46223112559),
  CMake built and ran the harness on Linux, macOS and Windows, and cross-compiled
  it for both Android ABIs and Switch. This is not a game or device build of
  Bullet, and premake integration has not been attempted. Each ABI,
  compiler, runtime, packaging, flags and debug/release combination requires
  a build and device validation; upstream portability is not proof here.
* Bullet's [3.25 license](https://github.com/bulletphysics/bullet3/blob/2c204c49e56ed15ec5fcfa71d199ab6d6570b3f5/LICENSE.txt)
  describes zlib terms for the repository except Extras and
  examples/ThirdPartyLibs. The experiment links only `src/BulletDynamics`,
  `src/BulletCollision` and `src/LinearMath`, with Extras and demos disabled;
  Bullet is fetched externally and not redistributed here. If adopted, audit
  actual included source and transitive components, preserve the notice in any
  source distribution, mark alterations and do not misrepresent origin. Product
  acknowledgment is appreciated but not required by that notice. The project
  `conanfile.py` itself says license `???`; compatibility/distribution needs
  maintainer/legal review, not an assumption based on permissive upstream terms.
* Neither maintenance nor determinism is free: pin/version, security/update and
  ABI strategy, reproduction across architecture/compiler/float modes, solver
  stability, failure isolation and an owner for future upgrades remain open.

## Required before reconsidering

1. Prototype real streamed world/vehicle contacts, CCD/fast impacts, bounded
   substeps and dropped-time policy, and single-root/event ownership with
   fallback; test steps, walls, moving/removed objects and penetrations.
2. Demonstrate constrained pelvis/limbs and animation mapping, pose velocities,
   bounded energy, repeated recovery, deterministic state transitions and
   handling of Foot IK, destruction and save/load without layout changes.
3. Build the chosen candidate across actual Android ABIs, Switch, MSVC/premake,
   desktop Conan/CMake; review notices and distribution compatibility.
4. Define device budgets and active-ped limits from measured CPU, allocations,
   memory, thermal and frame-time data on representative Android and supported
   hardware, then conduct real gameplay and mission tests per M7. Neither this
   isolated microbenchmark nor CI replaces these gates.

## Reproduce

See [`tests/ragdoll_spike/README.md`](../tests/ragdoll_spike/README.md) for
commands and the expected nonzero Bullet high-impact result. The custom
standalone sanity runs are in Linux CI. A separate test-only workflow fetches
the pinned Bullet version for desktop and Android/Switch cross-build probes; it
does not add Bullet to the game or replace testing on a device.
