# World, assets and streaming

## Asset-to-world path

```text
GTA_VC.DAT (or another selected DAT) and referenced definitions / archives
   -> model and texture definitions (IDE, TXD), placements (IPL), collision
   -> model-info and sector/world entities; geometry may not yet be resident
   -> streaming request -> archive read -> RW decode / dependency setup
   -> entity creates RW instance -> visibility selects it -> draw
   -> instance/model may later be removed to free memory
```

Start at `CFileLoader::LoadLevel` in [FileLoader.cpp](../../src/core/FileLoader.cpp)
and its definition/placement/model-loading helpers. The DAT directives refer
to other files, rather than embedding a whole world in the executable. Paths
and exact directives depend on the user's game data and build variant.
The code also loads auxiliary bundled data from [gamefiles](../../gamefiles).
Use the game's supported assets and licensing; this repository is not a
replacement distribution of the commercial data.

| Kind | Role | Code entry points |
|---|---|---|
| DAT | Level setup and file directives | [FileLoader.cpp](../../src/core/FileLoader.cpp) |
| IDE | Object/model definitions, names, draw distances and related metadata | `LoadObjectTypes` and model info in [src/modelinfo](../../src/modelinfo) |
| IPL | World placements and related spatial records | `LoadScene`, entity creation and [World.cpp](../../src/core/World.cpp) |
| IMG/DIR | Archive image and directory records for streaming, sector offsets and sizes | [Streaming.cpp](../../src/core/Streaming.cpp), [CdStream_posix.cpp](../../src/core/CdStream_posix.cpp) |
| DFF | RenderWare model geometry/clumps/atomics | `LoadClumpFile`, `LoadAtomicFile`, RW streaming in librw |
| TXD | Texture dictionary | [TxdStore.cpp](../../src/rw/TxdStore.cpp) |
| COL | Collision data, not necessarily identical to visible mesh | [ColStore.cpp](../../src/collision/ColStore.cpp), [Collision.cpp](../../src/collision/Collision.cpp) |
| IFP | Animation data | [AnimManager.cpp](../../src/animation/AnimManager.cpp) |
| SCM | Script program and mission behavior | [Script.cpp](../../src/control/Script.cpp) and related `Script*.cpp` |
| GXT | Localized text tables | [src/text](../../src/text) |

## Definitions, instances and spatial indexing

`CModelInfo` and derived types describe model IDs and their metadata, RW
model data, TXD associations and model-specific information. An IPL/entity
instance adds a transform, flags and world location; its live RW atomic or
clump may be created or destroyed separately. Many entities can reference one
model, and the same visible object can have separate collision geometry.
Investigate model, entity, RW instance and collision model separately when
tracking a leak or missing object.

`CWorld` divides the map into sectors containing category lists. Spatial
queries, nearby collision and render scans use these lists, rather than
traversing every object indiscriminately. Moving entities also participate in
the moving-entity list. Pool-backed allocations and references are in
[Pools.cpp](../../src/core/Pools.cpp); a model ID, pool handle, entity pointer
and RW pointer are not interchangeable identifiers.

## Streaming lifecycle

`CStreaming` uses `CStreamingInfo` records and request/loaded lists. The
states in [Streaming.h](../../src/core/Streaming.h) include `NOTLOADED`,
`INQUEUE`, `READING`, `STARTED` and `LOADED`. These are not all strictly linear:
requests can be removed or retried, and a large file can be started and then
finished later. IDs are partitioned using offsets for models, TXDs, collision
and animation, so identify the ID range before interpreting its record.

1. Callers including visibility and world-loading code request a model with
   flags indicating priority and/or retention. Dependencies such as TXDs and
   animations must be requested/resident when needed.
2. `Update` updates memory accounting, handles channel errors and pause,
   requests nearby/big-building models as applicable, removes distant RW
   instances, optionally streams ambient peds/vehicles, advances requests,
   and maintains collision near the player or remote vehicle.
3. `RequestModelStream` selects archive records by position/priority and can
   coalesce up to four adjacent files. It checks texture/animation readiness,
   buffer limits and special combinations. Oversized files use channel 0 and
   require channel 1 to be idle because of buffer sharing.
4. The CD stream layer reads sectors into a buffer. On supported POSIX builds,
   [CdStream_posix.cpp](../../src/core/CdStream_posix.cpp) implements channel
   I/O including worker-thread support; other platforms/configurations can use
   different code. `ProcessLoadingChannel` polls completion, makes memory
   space, converts buffers to objects and finishes a large-file second stage.
5. Model references, flags and dependency references constrain eviction.
   `RemoveModel`, `DeleteFarAwayRwObjects`, TXD refcounts and loaded vehicle
   policy are important. Error/retry can pause code after repeated failure.

A worker completing a disk read is not the same as a model becoming usable:
conversion, dependency validation and ownership updates still matter. See
`LoadRequestedModels`, `ConvertBufferToObject`, `FinishLoadingLargeFile` and
`RetryLoadFile` in [Streaming.cpp](../../src/core/Streaming.cpp). Do not assume
streaming calls are all synchronous, or that an entity owns its shared model.

## Collision availability and scene transitions

Collision is organized through `CColStore` and `CCollision`. Streaming updates
ensure collision near the active player or remote vehicle; loads, teleports,
interior transitions and restart paths may explicitly request a scene or wait
for required data. Rendering an object does not imply its collision is loaded,
and a visible high-detail mesh is not necessarily the collision mesh. For
queries and shape tests start at [Collision.cpp](../../src/collision/Collision.cpp)
and [World.cpp](../../src/core/World.cpp). For post-load order inspect
[GenericGameStorage.cpp](../../src/save/GenericGameStorage.cpp).

## Troubleshooting checklist

- Confirm game root and file case/path resolution, asset version, archives and
  DAT references. Follow `CFileMgr` and platform-specific file handling.
- Find the model ID/name and relevant IDE/IPL record; check current area,
  time-of-day and LOD before blaming the GPU.
- Log requested state, flags, archive offset, channel and TXD/animation
  dependencies; check errors and memory pressure before forcing retention.
- For collision issues check collision-store residency, collision model and
  world sector membership separately from RW visuals.
- For hangs or bad transitions inspect load/restart synchronization and channel
  completion; do not free a buffer or RW resource while it is still referenced.
