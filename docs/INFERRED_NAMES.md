# Inferred names

The binary carries no symbol table. A name is taken from the strongest witness available, in this order:

1. **Published source.** Functions, types and variables that descend from Quake III Arena, Return to Castle Wolfenstein /
   Enemy Territory, Qhull, zlib or minizip keep the published spelling.
2. **Strings in `cod2map.exe`.** Error and progress messages name routines, limits and options.
3. **Symbols of related original builds.** The World at War `cod2rad64` link map and console builds, the Call of Duty 4 Xbox 360 debug
   builds and the Black Ops dedicated server symbols name functions, types and members of the shared engine code. The Call of Duty 4
   map compiler, whose source is public, gives the names of the code both programs share.
4. **Descriptive names.** Code without any surviving witness is named after what it does, in the style of the surrounding
   Quake / Call of Duty code.

A spelling found in a sibling build is evidence for the name, not proof that this binary used it.

## Names chosen without evidence

These parts are new in World at War. The disk structures they write (`DiskWaterCell`, `DiskBurnableBlock`, `DiskLodInfo` and others) are
named by later symbol files; the names below are descriptive.

| Part | Files | Names |
| --- | --- | --- |
| Convex decomposition of collision meshes | `cod2map/collision_mesh.h`, `collision_mesh.cpp`, `collision_decompose.h`, `collision_decompose.cpp` | the classes `Vec3`, `VectorLess`, `MeshEdge`, `MeshTriangle`, `MeshKey`, `CollisionMesh`, `ConvexCluster` and all their members; `SegmentIntersectsTriangle`, `TrianglesIntersect`, `AddHullMeshes`, `Decompose` |
| Collision helpers | `cod2map/collision.cpp` | `CollisionVert`, `CollisionEdge`, `CompareMinsX`, `CompareMinsY`, `CompareMaxsX`, `CompareMaxsY`, `AddNonManifoldPoint` |
| Collision timers | `cod2map/collision_mesh.h`, `collision.cpp` | `g_validationTimer`, `g_hullTimer`, `g_intersectTriTimer`, `g_hullNormalTimer`, `g_welderTimer`, `s_meshBuildTime`, `s_clusterTime`, `s_writeTrisTime` |
| Water | `cod2map/water.h`, `water.cpp` | `WaterTileMap`, `ShoreCell` and the functions that build the water cells |
| Burnable grass | `cod2map/burnable.h`, `burnable.cpp` | the functions that collect and compact the burnable cells |
| Rasteriser | `cod2map/raster.h`, `raster.cpp` | `RasterVertex`, `RasterCallback`, `RasterInterpolant`, `RasterizeWinding` |
| Physics constraints | `src/physics/physconstraints_db.h` | the name of the header |
| Tool flags | `src/universal/surfaceflags.h` | `TOOL_SPLITGEO`, `TOOL_PHYSICSGEOM`, `TOOL_LIGHTPORTAL`, `TOOL_DONTSPLITLIGHTS`, after the key words of the surface parameter table |
| Unused member function | `src/universal/com_memory.cpp` | `HunkDebugScope` |
