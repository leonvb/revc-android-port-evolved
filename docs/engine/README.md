# reVC engine and game: source guide

This is a **descriptive source guide**, not a feature proposal or a claim of
perfect knowledge of the original proprietary engine. It describes this
repository's `modern` code as inspected at commit `32931928b31f2abea9680c607f4b29a02966111e`.
Build flags, platform backends, gameplay state and future changes can change
which path executes. Where source is incomplete, conditional or unverified,
that is stated rather than filled in by guesswork. The original game data is
not supplied by this guide: use a legally obtained compatible PC copy.

## Start here

1. [Architecture and frame lifecycle](architecture.md): ownership, startup,
   time, update order, rendering boundaries and shutdown.
2. [Renderer and graphics](renderer.md): RenderWare/librw, camera, visibility,
   render order, lights, materials, backends, shaders, post effects and debugging.
3. [World, assets and streaming](world-assets.md): file formats, model/instance
   ownership, sector scans, streaming requests, collision and loading transitions.
4. [Simulation and gameplay](gameplay.md): entity updates, physics, peds,
   vehicles, animation, cameras, combat, AI, scripts and feature limitations.
5. [Platform, input, UI, audio and persistence](platform-and-services.md):
   Android bridge, desktop input, front end, sound, saves and settings.
6. [Build, configuration and verification](build-and-testing.md): build graph,
   Android, desktop, Switch, flags, CI, test boundaries and troubleshooting.

For proposed changes rather than implementation facts, read the
[modernization roadmap](../README.md), especially [plan 07](../07-controls-camera-autosave-ragdoll-plan.md).
For practical host test commands, see [tests/README.md](../../tests/README.md).
The upstream rendering library has a separate
[librw architecture description](../../vendor/librw/ARCHITECTURE.MD).

## Reading conventions

- `Class::Method` names are search targets in the linked source files. Paths
  in this guide are links to the repository, not promises of a stable API.
- “Normal path” refers to a representative active-game frame; cutscenes,
  loading, menus, replay, pause, platform switches and build flags differ.
- `rw*` / `Rp*` are RenderWare-style interfaces; `rw::` refers to librw's
  C++ implementation. The game's `C*` classes own gameplay logic.
- CI builds and synthetic tests do **not** prove real-device performance,
  animation quality, save compatibility or mission safety.

## Quick map

| Area | Primary source directories |
|---|---|
| Platform shell, event loop, input bridges | [src/skel](../../src/skel), [Android launcher](../../android/launcher) |
| Frame, timer, game state, world, streaming | [src/core](../../src/core) |
| Renderer, HUD, weather, effects | [src/renderer](../../src/renderer), [src/rw](../../src/rw), [src/extras](../../src/extras) |
| RenderWare replacement and graphics devices | [vendor/librw](../../vendor/librw) |
| World objects, physics, collision | [src/entities](../../src/entities), [src/collision](../../src/collision), [src/objects](../../src/objects), [src/buildings](../../src/buildings) |
| Player, NPCs, vehicles, weapons, animation | [src/peds](../../src/peds), [src/vehicles](../../src/vehicles), [src/weapons](../../src/weapons), [src/animation](../../src/animation) |
| Scripts, traffic, game rules, navigation | [src/control](../../src/control) |
| Audio, text, saves | [src/audio](../../src/audio), [src/text](../../src/text), [src/save](../../src/save) |
| Bundled extra data and source translations | [gamefiles](../../gamefiles), [utils/gxt](../../utils/gxt) |
