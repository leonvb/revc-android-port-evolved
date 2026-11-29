# Simulation and gameplay systems

## Update structure

The normal frame enters `CGame::Process` ([Game.cpp](../../src/core/Game.cpp))
and then `CWorld::Process` ([World.cpp](../../src/core/World.cpp)). The game
processes subsystems in a deliberate sequence and skips parts when paused or
in special modes. World processing handles animation, entity control,
collision, movement correction and RW transform updates. Script-triggered
changes can therefore influence the same world's simulation frame. Cutscene,
replay, deletion and postponed-control paths are distinct; follow their guards
before changing ordering.

## Physical objects and collision

[CPhysical](../../src/entities/Physical.cpp) builds on `CEntity`, keeping
linear/angular movement, mass/forces and collision response. Concrete object,
ped and vehicle implementations override control logic. Collision uses
[collision models and queries](../../src/collision), with candidate entities
found through world sectors. `ApplyCollision`, collision points and `ProcessShift`
resolve contacts/movement; `CWorld::Process` retries unsafe moving objects and
marks stuck cases. This is game-specific legacy physics, not evidence of a
fully integrated Bullet solver. [ragdoll feasibility](../08-ragdoll-feasibility.md)
is a proposal/investigation; check that document and actual build sources
before treating it as production integration.

Timestep scaling, replay rules, multiple collision passes and ownership all
matter. Avoid applying a force, damage or sound effect twice just because the
contact resolution code has multiple passes.

## Player and pedestrians

[Ped.cpp](../../src/peds/Ped.cpp), [PlayerPed.cpp](../../src/peds/PlayerPed.cpp)
and related headers contain ped states, movement, control, combat reactions,
vehicle entry/exit, animation and environmental behavior. `CPad` provides
logical controls, not direct world movement. Modern movement features have
separate helpers under [src/peds](../../src/peds) and configuration under
[ModernConfig](../../src/core/ModernConfig.cpp). The existing Phase 5 work is
**partial**: locomotion/pivot/bailout groundwork, not implemented swimming or
mantling. Ped buoyancy or existing water reactions are not proof of swimming.
See [tests/README.md](../../tests/README.md) and
[traversal plan](../03-movement-and-traversal.md) for status and test limits.

Ped population, AI and combat are distributed across ped code, world control,
pathfinding, weapons and scripts; there is no single universal behavior-tree
entry point. For a specific action trace the state transition, inputs, chosen
animation, event/weapon logic and collision outcome.

## Vehicles, traffic and navigation

[Vehicle.cpp](../../src/vehicles/Vehicle.cpp) provides shared vehicle behavior;
[Automobile.cpp](../../src/vehicles/Automobile.cpp),
[Bike.cpp](../../src/vehicles/Bike.cpp) and [Boat.cpp](../../src/vehicles/Boat.cpp)
implement type-specific controls and effects. Handling, wheel/contact behavior,
buoyancy, damage, occupants and render callbacks connect simulation to assets.
Traffic and spawning are managed by classes in [src/control](../../src/control),
including car generation/control and pathfinding. The camera and renderer have
separate special cases for first-person vehicles and transparent components.

## Animation and skinning

[AnimManager.cpp](../../src/animation/AnimManager.cpp) loads and manages
animation blocks; associations select and blend active animations for a clump.
The `AnimBlend*` classes describe hierarchy, sequences, nodes and blend state.
`RpAnimBlendClumpUpdateAnimations` updates eligible clumps in world processing;
visibility and entity type influence how much is updated. Pose is then consumed
by the RenderWare hierarchy/skin pipeline. Animation timing, gameplay collision
and rendered bone transforms are related but not identical.

Optional foot IK code is a bounded visual feature, controlled by settings and
conditions; do not infer full physical IK, traversal or shipped-quality
animation from its presence. See [foot IK plan](../07-controls-camera-autosave-ragdoll-plan.md)
and tests for the current supported scope.

## Combat, camera, missions and systems

- [Weapons](../../src/weapons) handles weapon definitions, firing and weapon
  effects, with damage and hit responses spread across peds, vehicles and world.
- [Camera.cpp](../../src/core/Camera.cpp) and related camera code select and
  update camera modes, collision/follow behavior and RW camera transform.
  The camera affects visibility, streaming and audio listener state as well as
  what is seen. Modern camera/aim helpers are conditional; consult
  [plan 07](../07-controls-camera-autosave-ragdoll-plan.md) for caveats.
- [Script.cpp](../../src/control/Script.cpp) and neighboring opcode files
  implement the running script interpreter and gameplay commands. Missions,
  cutscenes, spawning, timers and save state can depend on script order.
- [Zones](../../src/core/Zones.cpp), clock/weather, population, pickups,
  garages, radar, stats and game logic are coordinated by `CGame::Process`.
  [CutsceneMgr](../../src/animation/CutsceneMgr.cpp) has its own lifecycle and
  special camera/skip paths. Never assume free-roam behavior holds in a mission.

## Changing a behavior safely

Trace physical state, script side effects and visual state separately. Exercise
new game, reload, pause, cutscene, vehicle entry/exit and frame-rate variants;
check real control and mission behavior in addition to host tests. Binary save
layouts and pool references can make seemingly harmless field changes unsafe;
see [persistence](platform-and-services.md).
