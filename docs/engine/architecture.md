# Architecture and frame lifecycle

## What runs

reVC is a native C++ reimplementation of Vice City's game logic and platform
integration, using compatible game data supplied separately. Its gameplay,
world and RenderWare-style render calls are separate concerns, but they are
not a modern isolated engine with strict public module boundaries: globals,
singletons, pools, fixed arrays and compile-time variants are common. A change
in one phase can affect a later phase in the same frame.

The app-facing skeleton provides windows, input, timing, device setup and
`RsEventHandler` dispatch. See [SDL skeleton](../../src/skel/sdl2/sdl2.cpp),
[GLFW skeleton](../../src/skel/glfw/glfw.cpp),
[Windows skeleton](../../src/skel/win/win.cpp) and
[main game entry](../../src/core/main.cpp). Which one is compiled depends on
build configuration. On Android, Java hosts the SDL activity and the game is
`libreVC.so`, not a standalone desktop executable; see
[platform and services](platform-and-services.md).

```text
platform events + clock   Android UI thread / SDL or desktop backend
          |                                  |
          v                                  v
Rs event dispatch / input adapters -> CPad state -> CGame::Process
                                               |-> scripts, world, camera, streaming
                                               |-> audio service
                                               v
                           visibility -> RenderWare scene -> effects -> HUD -> present
```

This is a conceptual dependency map, not a claim that every path is threaded
or runs in exactly that order. In particular, streaming may involve I/O workers,
and Android touch and native frame processing have different thread contexts.

## Initialisation and ownership

- `CGame::InitialiseOnceBeforeRW` in [Game.cpp](../../src/core/Game.cpp)
  initialises the file manager and CD streaming infrastructure, plus optional
  configuration under guards.
- RenderWare/plugin initialisation creates `Scene.camera` and `Scene.world`,
  associates the camera with the world, sets up lights, texture/visibility
  stores and HUD resources. The camera has render and depth rasters; plugin
  registration must happen at the appropriate stage before objects using it
  are created.
- `InitialiseOnceAfterRW` sets up timer, handling/surfaces, time cycle, audio
  and other once-only services. `CGame::Initialise("DATA\\GTA_VC.DAT")` in `InitialiseGame` then
  starts world/pool/animation/collision/streaming/game subsystems and loads
  level data. The exact order and guards are in `CGame::Initialise`, not a
  general-purpose dependency-injection system.
- A restart or load has additional paths (`InitialiseWhenRestarting`, save
  loading and scene streaming) and is not equivalent to process startup.
  Shutdown functions tear down in stages. Do not assume an object survives a
  restart simply because the OS process survives.

## Normal active frame

`Idle` in [main.cpp](../../src/core/main.cpp) is a useful entry point:

1. `CTimer::Update`, per-frame sprite/font and point-light setup.
2. `CGame::Process` updates input, cutscene/front end, zones and streaming;
   when not paused it also processes clock/weather, scripts, collision
   maintenance, population/vehicles, effects, world and camera. Conditions
   alter this sequence; consult [Game.cpp](../../src/core/Game.cpp).
3. `DMAudio.Service` runs. Restart/load and null-render arguments can return
   early. Time-of-day lights are prepared before world rendering.
4. In a normal visible gameplay frame, construct render lists and call entity
   `PreRender` **before** camera begin-update, including cutscene-shadow work.
   Set the appropriate clip/fog values, clear/begin camera, render world,
   optional passes, effects, motion blur and 2D HUD. Menus, fade and after-fade
   overlay follow; end camera update and present raster. See [renderer](renderer.md)
   for the actual normal pass order.
5. The front-end, loading and cutscene paths can bypass or change this flow.
   Paused simulation is not equivalent to a stopped UI/event loop.

Inside `CGame::Process`, scripts run before `CWorld::Process`; camera, zones
and many effects are processed after world simulation. The specific sequence
is important: do not invoke an event, damage, physics or script callback a
second time in a render-only effect.

## World update and entity lifetime

`CWorld::Process` in [World.cpp](../../src/core/World.cpp) iterates moving
entities, updates eligible clump animations, calls `ProcessControl`, retries
postponed control, performs collision passes and shifts for unsafe positions,
and updates RW matrices/frames. Replay and cutscene-only paths differ. Entity
creation, removal and streaming can invalidate a pointer; render list entries
are not a general lifetime guarantee. [Pools.cpp](../../src/core/Pools.cpp)
and [templates.h](../../src/core/templates.h) provide pool references/handles. Resolve a valid pool handle when needed rather than holding an unvalidated
pointer across frames or streaming. `GetAt` compares the stored flag/ID but
does not generally bounds-check arbitrary handles, and the finite ID can wrap;
it is not a universal lifetime or safety guarantee.

`CPlaceable` supplies transform, `CEntity` adds model/RW object and world
membership, and `CPhysical` adds movement and collision behavior; see
[entities](../../src/entities). Derived peds, vehicles and objects have their
own control and lifecycle. A visual RW frame or skin palette is not the same
thing as the gameplay position/collision representation.

## Time and determinism

`CTimer` in [Timer.cpp](../../src/core/Timer.cpp) and
[Timer.h](../../src/core/Timer.h) computes scaled elapsed time, pause state,
clipped and non-clipped timestep and counters. In the relevant path,
`ms_fTimeStep = elapsed_seconds * 50`: a 1/30-second frame is about 1.667,
not 0.0333. It is clipped to 3.0 outside the replay exception, with a separate
non-clipped value. The `FIX_BUGS` path also tracks accumulated 30 Hz logical
frames. Replay and recording alter behavior. **This is not a globally fixed
physics-step guarantee.** High FPS fixes and frame pacing cover selected paths;
check each algorithm before assuming frame independence or determinism.

`CModernConfig`, [ModernFrameRate.h](../../src/core/ModernFrameRate.h) and
platform loops control target/pacing policy separately from the simulation
step. An OS display-rate request is a hint, not a guarantee of delivered FPS.
See [build and testing](build-and-testing.md) and the implementation status in
[plan 07](../07-controls-camera-autosave-ragdoll-plan.md).

## Debugging a lifecycle problem

1. Determine build flags, platform backend, menu/cutscene/replay/pause state,
   and whether the issue occurs on new game, load or restart.
2. Break at platform event dispatch, `Idle`, `CGame::Process` and the relevant
   subsystem; record frame, scaled/unscaled time and state transition.
3. Trace ownership through pool, world list, RW object and streaming state;
   avoid dereferencing an object after stream-out or deletion.
4. Separate a simulation defect from an after-the-fact `PreRender`/render
   modification and from actual GPU presentation.
