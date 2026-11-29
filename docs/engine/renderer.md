# Renderer and graphics

This page follows a visible scene from game entities to draw calls. It describes
the legacy RenderWare-style renderer **as implemented here**, not a deferred,
physically based or guaranteed modern rendering pipeline. The game's
`NEW_RENDERER` macro is an existing alternate world-rendering path; its name
does not mean the Phase 6 roadmap has been delivered. The exact path depends on
[config.h](../../src/core/config.h), platform, backend and runtime settings.

## Layers and data flow

```text
camera + sector entities + weather/time + streamed assets
     -> CRenderer visibility, LOD, streaming requests and render lists
     -> CEntity::PreRender / Render and special entity callbacks
     -> RW camera, clump/atomic, geometry, material, texture, lights, states
     -> librw pipeline: instance/convert geometry, set state and shaders
     -> selected device (GL3/GLES, D3D9, or null) -> raster/present
     -> optional post effects, HUD and platform overlay
```

The game-level renderer is [Renderer.cpp](../../src/renderer/Renderer.cpp);
visibility callbacks and alpha lists are in
[VisibilityPlugins.cpp](../../src/rw/VisibilityPlugins.cpp). RW objects,
render states and device abstraction are implemented in
[librw](../../vendor/librw/src), whose
[architecture notes](../../vendor/librw/ARCHITECTURE.MD) explain plugin and
pipeline mechanics. The RW world is a rendering construct; the game's
[CWorld](../../src/core/World.cpp) is the spatial/gameplay world.

## RW building blocks

- **Frame**: transform hierarchy. An object's local-to-world transform is
  derived through parent frames; hierarchy and skin data matter for animation.
- **Geometry**: vertices, attributes, indices, meshes and materials shared by
  atomics. A mesh generally corresponds to a material draw.
- **Atomic**: renderable instance referencing geometry and a frame; callbacks
  can choose a pipeline or defer alpha pieces. **Clump**: collection of atomics
  and frames, used for multipart models and characters.
- **Material/texture/raster**: material carries color, surface properties and
  texture; a texture refers to a raster holding image/device data. TXD stores
  group textures; lifetime and reference counting are important for streaming.
- **Camera**: frame, projection/view window, clipping planes, framebuffer and
  z-buffer. `BeginUpdate` establishes an active render target; `EndUpdate`
  ends it; showing the raster presents to the display. Never assume a scene
  can safely issue draws outside the camera update period.
- **Lights** and **world**: world associates cameras and lights. Plugins
  attach extra data/callbacks to RW objects through registered offsets. librw
  separates platform data conversion (driver) from device rendering, with one
  selected device in a build; see its architecture document.

Game model information is not the same as a live `CEntity` or its RW instance.
One model may be used by many entities. The loader populates model info, while
visibility and streaming decide when a usable RW instance exists. Details:
[world and assets](world-assets.md).

## Frame setup and pass order

Read `Idle`, `RenderScene`, `RenderEffects`, `Render2dStuff` and the
`DoRWStuff*` functions in [main.cpp](../../src/core/main.cpp) together. The
following is the **standard `RenderScene` branch**, not all branches:

1. Update time-of-day lights and water preparation; construct the visibility
   lists and `PreRender` the scene before beginning the camera update.
2. `DoRWStuffStartOfFrame_Horizon` recalculates aspect/view size, associates
   visibility camera, clears the camera, begins update, updates the camera view
   matrix and draws the sky background. `DefinedState` establishes baseline RW
   state. Clear flags, fog and clipping are set by the surrounding code.
3. Render clouds/horizon and roads. Draw corona reflections and other opaque
   non-road entities. Draw opaque water and boats; draw fading underwater
   entities, then transparent water and fading entities, followed by
   rain/sun reflection. The separate underwater/boat/alpha queues exist because
   water and alpha compositing order matters.
4. The optional extended-pipeline environment map runs after the scene,
   followed by debug drawing. `RenderEffects` draws glass, water cannons, special effects, ropes, shadows,
   skidmarks, antennas, rubbish, coronas, particles, weapon effects and
   first-person vehicle in code-defined order. There are conditional additions.
5. Screen droplets (when enabled), then camera motion blur/colour filter and
   other guarded effects run according to the enclosing path.
   Draw HUD and other 2D layers, menu, fade and after-fade overlays in the
   order selected by `Idle`.
6. `DoRWStuffEndOfFrame` ends camera update and calls `RsCameraShowRaster`.

The code has `NEW_RENDERER` alternatives and menu/fade early-outs. For an exact
bug trace, follow your build's preprocessor output and runtime conditions,
not a simplified universal pass diagram.

## Visibility, LOD and streaming coupling

`CRenderer::ConstructRenderList` clears/prepares lists, processes occlusion and
calls `ScanWorld`. `ScanWorld` computes a camera-based footprint and scans
world sectors. `ScanSectorList` / entity setup check criteria including area,
time, on-screen/frustum, distance, LOD and occlusion; eligible entities enter
appropriate visible or fading lists. When a needed model is missing, the
renderer can request streaming instead of drawing it immediately. Inspect
`SetupEntityVisibility`, `SetupBigBuildingVisibility`, `ShouldModelBeStreamed`
and the `Scan*` functions in [Renderer.cpp](../../src/renderer/Renderer.cpp).
Exact conditions and priority vary with entity/model type and feature flags.

`PreRender` may update animation-related and visual state and submit effects;
it is not a pure visibility query. Game-side occluder work is in
[Occlusion.cpp](../../src/renderer/Occlusion.cpp), not a promise of modern GPU
hardware occlusion queries. Big-building/LOD, timed models and streaming can
make an entity disappear even when its triangle geometry itself is valid.

## Transparency and special entity rendering

`CVisibilityPlugins` maintains sorted alpha atomic/entity lists and separate
boat/underwater handling. `RenderAtomicList` traverses from tail toward head;
`RenderFadingEntities` handles distance-fade and model-specific no-Z-write
cases. Vehicle rendering sets up vehicle-specific callback variables, renders
occupants, draws the vehicle and then alpha atomics; culling state changes
around it. `RenderFirstPersonVehicle` is a special later pass. Source:
[VisibilityPlugins.cpp](../../src/rw/VisibilityPlugins.cpp),
[Renderer.cpp](../../src/renderer/Renderer.cpp).

Alpha blending, alpha test, depth test, depth writes and face culling are
separate states. In particular, blended surfaces rendered out of order or with
depth writes enabled can incorrectly occlude surfaces behind them. Distance
sorting is not a complete solution to intersecting transparent geometry.
Callers that change a state must restore it or use `DefinedState` at an
appropriate boundary; see [RwHelper.cpp](../../src/rw/RwHelper.cpp).

The GL backend has an optional GS alpha-test emulation path: for certain alpha
and depth-write states `drawInst_GSemu` makes two draws with different alpha
comparisons and depth-write behavior. This reproduces a legacy framebuffer-only
case, not order-independent transparency. See
[gl3render.cpp](../../vendor/librw/src/gl/gl3render.cpp) and `PS2_ALPHA_TEST`
in [config.h](../../src/core/config.h).

## Lighting, sky, fog, water and shadows

`CTimeCycle` interpolates the configured time/weather values into current
ambient, directional, sky, fog, water and other parameters; see
[Timecycle.cpp](../../src/renderer/Timecycle.cpp) and
[Weather.cpp](../../src/renderer/Weather.cpp). `SetLightsWithTimeOfDayColour` in
[Lights.cpp](../../src/rw/Lights.cpp) sets ambient and directional colours,
updates sun direction, and includes lightning/brightness effects. Objects,
vehicles and pedestrians may use different ambient colours; entity-specific
`SetupLighting` / `RemoveLighting` modify the context around their draw.

Sky/cloud rendering is in [Clouds.cpp](../../src/renderer/Clouds.cpp); water
mesh preparation/draw and wave-related behavior are in
[WaterLevel.cpp](../../src/renderer/WaterLevel.cpp).
Game shadows are handled by [Shadows.cpp](../../src/renderer/Shadows.cpp),
including legacy projected/static effects; they are not evidence that all
objects cast real-time shadow maps. Coronas, particles, skidmarks, glass and
similar systems submit their own geometry/state in dedicated passes.

## Backend, pipelines and shaders

The vendored [librw CMake](../../vendor/librw/CMakeLists.txt) selects a device.
The OpenGL implementation is under [src/gl](../../vendor/librw/src/gl), D3D9
under [src/d3d](../../vendor/librw/src/d3d), and a null backend also exists.
GL3 is used for Android's OpenGL ES path; don't equate the backend name with a
requirement for desktop OpenGL on a phone. The shell/windowing selection is
separate from the graphics device selection.

Typical GL default atomic rendering in
[gl3render.cpp](../../vendor/librw/src/gl/gl3render.cpp):

1. Set world matrix from the atomic's frame and enumerate lights when geometry
   is flagged for lighting. Set vertex input from instanced buffers/attributes.
2. For each mesh, set material/surface properties and texture, enable vertex
   alpha when required, choose a default shader variant for light/alpha-test
   state, flush cached state and issue indexed draw(s).
3. Skinning and material effects have separate pipeline code in
   [gl3skin.cpp](../../vendor/librw/src/gl/gl3skin.cpp) and
   [gl3matfx.cpp](../../vendor/librw/src/gl/gl3matfx.cpp). Immediate-mode 2D
   and 3D primitives use [gl3immed.cpp](../../vendor/librw/src/gl/gl3immed.cpp).

Shader inputs and matrices are declared in
[shader headers](../../vendor/librw/src/gl/shaders/header.vert); shader source
and generated includes live alongside one another. Uniform registration/cache
and update logic is in [gl3shader.cpp](../../vendor/librw/src/gl/gl3shader.cpp).
Review the generation scripts/Makefile before editing only a source or only a
generated include. Game-specific extended shaders and scripts are in
[src/extras/shaders](../../src/extras/shaders); custom pipeline setup is in
[custompipes.cpp](../../src/extras/custompipes.cpp). Extended pipelines require
librw and are conditional. Runtime selection can change which is active.

## Environment maps, postprocessing and resolution

Under `EXTENDED_PIPELINES`, the Neo vehicle path can render a separate
camera-texture environment map. In [custompipes.cpp](../../src/extras/custompipes.cpp)
the default map size is 128, the main camera update is temporarily ended, the
map camera is cleared and renders selected scene lists, optional masking is
applied, then main camera update resumes. This is a special reflection effect,
not a full scene-wide physically based reflection system.

[Camera.cpp](../../src/core/Camera.cpp) invokes motion blur;
[MBlur.cpp](../../src/renderer/MBlur.cpp) uses the classic implementation or
`CPostFX` under `EXTENDED_COLOURFILTER`. The extended implementation and screen
droplets live in [src/extras](../../src/extras). These effects depend on
camera-sized buffers and state; test resolution change, first frame, pause and
camera recreation. Android render scale is controlled through
[TouchControls.cpp](../../src/skel/android/TouchControls.cpp) and device code;
it renders the 3D + HUD frame at reduced internal resolution before upscale.
The Java touch overlay is separate from that game frame.

## Practical investigations

| Symptom | Start with |
|---|---|
| Entire object missing | model/texture loaded? area/time/LOD? sector scan, occlusion and frustum? instance exists? |
| Flicker or popping | streaming state and dependencies, LOD thresholds, occlusion and depth/alpha state |
| Wrong texture or black material | TXD slot/refcount, texture lookup, material binding, asset format/backend conversion |
| Incorrect transparent water/vehicle | alpha list membership and traversal, water order, alpha test/blend, cull and Z-write restoration |
| Wrong character pose | animation hierarchy/skin palette, RW frame updates, visual vs physical transform |
| Wrong time-of-day or fog | weather/timecycle interpolation, lights, scene camera clip/fog state |
| Broken resize/post FX | camera rasters, post-FX buffer recreation, viewport, render scale, begin/end update pairing |
| Backend-only corruption | instancing and shader variant, attributes, uniform state, GL/D3D device differences |

Capture a frame on the actual backend/device if possible; log the entity/model
ID, selected list, RW material, states and draw order. A CPU source test does
not establish pixel correctness or mobile GPU behavior.
