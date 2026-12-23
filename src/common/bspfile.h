/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Foobar; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/

#ifdef _TTIMOBUILD
#include "qfiles.h"
#include "surfaceflags.h"
#else
#include "../src/qcommon/qfiles.h"
#include "../src/universal/surfaceflags.h"
#endif

extern unsigned int diskBrushModelCount;
extern DiskModel diskBrushModels[MAX_MAP_MODELS];
extern int numShaders;
extern dmaterial_t dshaders[MAX_MAP_MATERIALS];
extern int numLightBytes;
extern byte lightBytes[MAX_MAP_LIGHTBYTES];
extern LightGridHeader lightGridHeader;
extern byte lightGridRowData[MAX_MAP_LIGHTGRID_ROWDATA];
extern int lightGridRowDataUsed;
extern GfxLightGridEntry lightGridEntries[MAX_MAP_LIGHTGRID_ENTRIES];
extern int lightGridEntryCount;
extern GfxLightGridColors lightGridColors[MAX_MAP_LIGHTGRID_COLORS];
extern int lightGridColorCount;
extern int numplanes;
extern dplane_t dplanes[MAX_MAP_PLANES];
extern int numbrushsides;
extern dbrushside_t dbrushsides[MAX_MAP_BRUSHSIDES];
extern byte dbrushsideEdgeCounts[MAX_MAP_BRUSHSIDES];
extern int numbrushedges;
extern byte dbrushedges[MAX_MAP_BRUSHEDGES];
extern int numbrushes;
extern dbrush_t dbrushes[MAX_MAP_BRUSHES];
extern int numbrushverts;
extern vec3_t dbrushverts[MAX_MAP_BRUSHVERTS];
extern byte dbrushvertsCounts[MAX_MAP_BRUSHSIDES];
extern int numuinds;
extern unsigned short duinds[MAX_MAP_COLLISIONINDS];
extern int diskTriSoupCount[2];
extern DiskTriangleSoup diskTriSoups[2][MAX_MAP_TRIANGLE_SURFS];
extern int drawIndexCount[2];
extern unsigned short drawIndexes[2][MAX_MAP_DRAW_INDICES];
extern int numCullGroups;
extern DiskGfxCullGroup cullGroups[2][MAX_MAP_CULLGROUPS];
extern int numCullGroupIndexes;
extern int cullGroupIndexes[MAX_MAP_CULLGROUP_INDEXES];
extern int numPortalVerts;
extern vec3_t dportalVerts[MAX_MAP_PORTAL_VERTS];
extern int diskAabbTreeCount[2];
extern DiskGfxAabbTree diskAabbTrees[2][MAX_MAP_AABB_TREES];
extern int numCells;
extern DiskGfxCell dcells[MAX_MAP_CELLS];
extern int numPortals;
extern DiskGfxPortal dportals[MAX_MAP_BSP_PORTALS];
extern int numnodes;
extern dnode_t dnodes[MAX_MAP_NODES];
extern int numleafs;
extern DiskLeaf dleafs[MAX_MAP_LEAFS];
extern int diskVertCount[2];
extern DiskGfxVertex diskGfxVertices[2][MAX_MAP_DRAW_VERTS];
extern int numleafbrushes;
extern int dleafbrushes[MAX_MAP_LEAFBRUSHES];
extern int numleafsurfaces;
extern int dleafsurfaces[MAX_MAP_LEAFFACES];
extern int collisionVertCount;
extern vec3_t collisionVerts[MAX_MAP_COLLISIONVERTS];
extern int collisionTriCount;
extern unsigned short collisionTris[MAX_MAP_COLLISIONTRIS * 3];
extern byte collisionTriEdgeIsWalkable[(MAX_MAP_COLLISIONTRIS * 3 + 7) / 8];
extern int collisionBorderCount;
extern dcollisionBorder_t collisionBorders[MAX_MAP_COLLISIONBORDERS];
extern int collisionPartCount;
extern dcollisionPartition_t collisionParts[MAX_MAP_COLLISIONPARTITIONS];
extern int collisionAabbCount;
extern CollisionAabbTree collisionAabbs[MAX_MAP_COLLISIONAABBS];
extern int numVisBytes;
extern byte visBytes[MAX_MAP_VISIBILITY];
extern int entdatasize;
extern char dEntstring[MAX_MAP_ENTSTRING];
extern int primaryLightCount;
extern DiskPrimaryLight primaryLights[MAX_MAP_PRIMARY_LIGHTS];
extern int lightRegionCount;
extern byte lightRegions[MAX_MAP_LIGHTREGIONS];
extern int lightRegionHullCount;
extern DiskLightRegionHull lightRegionHulls[MAX_MAP_LIGHTREGIONS * MAX_HULLS_PER_LIGHT];
extern int lightRegionAxisCount;
extern DiskLightRegionAxis lightRegionAxes[MAX_MAP_LIGHTREGION_AXES];
extern byte dpaths[MAX_MAP_PATHBYTES];
extern unsigned int numReflectionProbes;
extern DiskReflectionProbe reflectionProbes[MAX_MAP_REFLECTION_PROBES];
extern int diskVertLayerDataUsed;
extern byte diskVertLayerData[MAX_MAP_VERTEX_LAYER_DATA];
extern DiskWaterHeader waterHeader;
extern int numWaterCells;
extern DiskWaterCell *waterCells;
extern DiskBurnableHeader burnableHeader;
extern int numBurnableCells;
extern DiskBurnableCell burnableCells[MAX_MAP_BURNABLECELLS][MAX_MAP_BURNABLECELLS];
extern unsigned int burnableCellDataCount;
extern DiskBurnableBlock *burnableCellData;
extern int numSimpleLightmapBytes;
extern byte simpleLightmapBytes[MAX_MAP_SIMPLELIGHTMAPBYTES];
extern unsigned int numLodChains;
extern DiskLodChain *diskLodChains;
extern unsigned int numLodInfos;
extern DiskLodInfo *diskLodInfos;
extern unsigned int numLodSurfaces;
extern unsigned int *diskLodSurfaces;
extern int numLightCoronas;
extern DiskGfxLightCorona lightCoronas[MAX_MAP_LIGHT_CORONAS];
extern char bspFileExtension[11];
extern char prtFileExtension[11];
extern char polyFileExtension[11];
extern int pathSize;

void	LoadBSPFile( const char *filename, int allowOldVersion );
void	WriteBSPFile( const char *filename, bool useTempFile );
void	InitWaterCells( void );
void	InitBurnableCells( void );
void	PrintBSPFileSizes( int fileSize );

//===============

typedef struct epair_s {
	struct epair_s	*next;
	char	*key;
	char	*value;
} epair_t;

typedef struct {
	vec3_t		origin;
	struct bspbrush_s	*brushes;
	struct bspbrush_s *physicsBrushes;
	struct parseMesh_s	*patches;
	struct terrainSurface_s *terrainSurfaces;	// intermediate terrain meshes, emitted by SubdivideTerrain
	int			firstDrawSurf;
	unsigned int firstTriSurf[2];
	epair_t		*epairs;
	int mapFileIndex;
	int entitynum;
} entity_t;

extern	int			num_entities;
extern	entity_t	entities[MAX_MAP_ENTITIES];

void	ParseEntities( void );
void	UnparseEntities( void );
void UnparseEntitiesWithOrigins( void );

void 	SetKeyValue( entity_t *ent, const char *key, const char *value );
const char 	*ValueForKey( const entity_t *ent, const char *key );
const char *ValueForKey( const epair_t *pair, const char *key );
// will return "" if not present

vec_t	FloatForKey( const entity_t *ent, const char *key );
void 	GetVectorForKey( const entity_t *ent, const char *key, vec3_t vec );

// entity key/value pairs
epair_t *ParseEpair( const char *key, const char **data_p );
epair_t *EPairList_SetKeyValue( epair_t *list, const char *key, const char *value );
bool EPairList_HasKey( const epair_t *list, const char *key );

void	PrintEntity( const entity_t *ent );

const char *GetBspExtension( void );
const char *GetPrtExtension( void );
const char *GetPolyExtension( void );
