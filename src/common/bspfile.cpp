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

#include "cmdlib.h"
#include "mathlib.h"
#include "../src/universal/com_vector.h"
#include "bspfile.h"
#include "../src/universal/q_shared.h"
#include "../src/universal/q_parse.h"
#include "../src/universal/assertive.h"
#include <windows.h>
#include <stddef.h>

#define LittleShort( x )	LittleShort_Util( x )
#define LittleLong( x )		LittleLong_Util( x )

#define BSP_EXTENSION_SUFFIX		"bsp"
#define PORTAL_EXTENSION_SUFFIX		"prt"
#define POLYFILE_EXTENSION_SUFFIX	"poly"

//=============================================================================

#include <limits.h>

unsigned int diskBrushModelCount;
DiskModel diskBrushModels[MAX_MAP_MODELS];
int numShaders;
dmaterial_t dshaders[MAX_MAP_MATERIALS];
int numLightBytes;
byte lightBytes[MAX_MAP_LIGHTBYTES];
LightGridHeader lightGridHeader;
byte lightGridRowData[MAX_MAP_LIGHTGRID_ROWDATA];
int lightGridRowDataUsed;
GfxLightGridEntry lightGridEntries[MAX_MAP_LIGHTGRID_ENTRIES];
int lightGridEntryCount;
GfxLightGridColors lightGridColors[MAX_MAP_LIGHTGRID_COLORS];
int lightGridColorCount;
int numplanes;
dplane_t dplanes[MAX_MAP_PLANES];
int numbrushsides;
dbrushside_t dbrushsides[MAX_MAP_BRUSHSIDES];
byte dbrushsideEdgeCounts[MAX_MAP_BRUSHSIDES];
int numbrushedges;
byte dbrushedges[MAX_MAP_BRUSHEDGES];
int numbrushes;
dbrush_t dbrushes[MAX_MAP_BRUSHES];
int numbrushverts;
vec3_t dbrushverts[MAX_MAP_BRUSHVERTS];
byte dbrushvertsCounts[MAX_MAP_BRUSHSIDES];
int numuinds;
unsigned short duinds[MAX_MAP_COLLISIONINDS];
int diskTriSoupCount[2];
DiskTriangleSoup diskTriSoups[2][MAX_MAP_TRIANGLE_SURFS];
int drawIndexCount[2];
unsigned short drawIndexes[2][MAX_MAP_DRAW_INDICES];
int numCullGroups;
DiskGfxCullGroup cullGroups[2][MAX_MAP_CULLGROUPS];
int numCullGroupIndexes;
int cullGroupIndexes[MAX_MAP_CULLGROUP_INDEXES];
int numPortalVerts;
vec3_t dportalVerts[MAX_MAP_PORTAL_VERTS];
int diskAabbTreeCount[2];
DiskGfxAabbTree diskAabbTrees[2][MAX_MAP_AABB_TREES];
int numCells;
DiskGfxCell dcells[MAX_MAP_CELLS];
int numPortals;
DiskGfxPortal dportals[MAX_MAP_BSP_PORTALS];
int numnodes;
dnode_t dnodes[MAX_MAP_NODES];
int numleafs;
DiskLeaf dleafs[MAX_MAP_LEAFS];
int diskVertCount[2];
DiskGfxVertex diskGfxVertices[2][MAX_MAP_DRAW_VERTS];
int numleafbrushes;
int dleafbrushes[MAX_MAP_LEAFBRUSHES];
int numleafsurfaces;
int dleafsurfaces[MAX_MAP_LEAFFACES];
int collisionVertCount;
vec3_t collisionVerts[MAX_MAP_COLLISIONVERTS];
int collisionTriCount;
unsigned short collisionTris[MAX_MAP_COLLISIONTRIS * 3];
byte collisionTriEdgeIsWalkable[(MAX_MAP_COLLISIONTRIS * 3 + 7) / 8];
int collisionBorderCount;
dcollisionBorder_t collisionBorders[MAX_MAP_COLLISIONBORDERS];
int collisionPartCount;
dcollisionPartition_t collisionParts[MAX_MAP_COLLISIONPARTITIONS];
int collisionAabbCount;
CollisionAabbTree collisionAabbs[MAX_MAP_COLLISIONAABBS];
int numVisBytes;
byte visBytes[MAX_MAP_VISIBILITY];
int entdatasize;
char dEntstring[MAX_MAP_ENTSTRING];
int primaryLightCount;
DiskPrimaryLight primaryLights[MAX_MAP_PRIMARY_LIGHTS];
int lightRegionCount;
byte lightRegions[MAX_MAP_LIGHTREGIONS];
int lightRegionHullCount;
DiskLightRegionHull lightRegionHulls[MAX_MAP_LIGHTREGIONS * MAX_HULLS_PER_LIGHT];
int lightRegionAxisCount;
DiskLightRegionAxis lightRegionAxes[MAX_MAP_LIGHTREGION_AXES];
unsigned int numReflectionProbes;
DiskReflectionProbe reflectionProbes[MAX_MAP_REFLECTION_PROBES];
int diskVertLayerDataUsed;
byte diskVertLayerData[MAX_MAP_VERTEX_LAYER_DATA];
DiskWaterHeader waterHeader;
int numWaterCells;
DiskWaterCell *waterCells;
DiskBurnableHeader burnableHeader;
int numBurnableCells;
DiskBurnableCell burnableCells[MAX_MAP_BURNABLECELLS][MAX_MAP_BURNABLECELLS];
unsigned int burnableCellDataCount;
DiskBurnableBlock *burnableCellData = 0;
int pathSize = 0;
byte dpaths[MAX_MAP_PATHBYTES];
int numSimpleLightmapBytes;
byte simpleLightmapBytes[MAX_MAP_SIMPLELIGHTMAPBYTES];
unsigned int numLodChains;
DiskLodChain *diskLodChains;
unsigned int numLodInfos;
DiskLodInfo *diskLodInfos;
unsigned int numLodSurfaces;
unsigned int *diskLodSurfaces;
int numLightGrid2dLights;
byte lightGrid2dLights[MAX_MAP_LIGHTGRID2D_LIGHTS * 32];
int numLightGrid2dIndices;
byte lightGrid2dIndices[MAX_MAP_LIGHTGRID2D_INDICES * 8];
int numLightGrid2dPoints;
byte lightGrid2dPoints[MAX_MAP_LIGHTGRID2D_POINTS * 24];
int numLightGrid2dCells;
byte lightGrid2dCells[MAX_MAP_LIGHTGRID2D_CELLS * 56];
int numLightCoronas;
DiskGfxLightCorona lightCoronas[MAX_MAP_LIGHT_CORONAS];
int num_entities;
entity_t entities[MAX_MAP_ENTITIES];
char bspFileExtension[11];
char prtFileExtension[11];
char polyFileExtension[11];

const char *LumpType_strings[] = {
	"LUMP_MATERIALS",
	"LUMP_LIGHTBYTES",
	"LUMP_LIGHTGRIDENTRIES",
	"LUMP_LIGHTGRIDCOLORS",
	"LUMP_PLANES",
	"LUMP_BRUSHSIDES",
	"LUMP_BRUSHSIDEEDGECOUNTS",
	"LUMP_BRUSHEDGES",
	"LUMP_BRUSHES",
	"LUMP_TRIANGLES",
	"LUMP_DRAWVERTS",
	"LUMP_DRAWINDICES",
	"LUMP_CULLGROUPS",
	"LUMP_CULLGROUPINDICES",
	"LUMP_OBSOLETE_1",
	"LUMP_OBSOLETE_2",
	"LUMP_OBSOLETE_3",
	"LUMP_OBSOLETE_4",
	"LUMP_OBSOLETE_5",
	"LUMP_PORTALVERTS",
	"LUMP_OBSOLETE_6",
	"LUMP_UINDS",
	"LUMP_BRUSHVERTSCOUNTS",
	"LUMP_BRUSHVERTS",
	"LUMP_AABBTREES",
	"LUMP_CELLS",
	"LUMP_PORTALS",
	"LUMP_NODES",
	"LUMP_LEAFS",
	"LUMP_LEAFBRUSHES",
	"LUMP_LEAFSURFACES",
	"LUMP_COLLISIONVERTS",
	"LUMP_COLLISIONTRIS",
	"LUMP_COLLISIONEDGEWALKABLE",
	"LUMP_COLLISIONBORDERS",
	"LUMP_COLLISIONPARTITIONS",
	"LUMP_COLLISIONAABBS",
	"LUMP_MODELS",
	"LUMP_VISIBILITY",
	"LUMP_ENTITIES",
	"LUMP_PATHCONNECTIONS",
	"LUMP_REFLECTION_PROBES",
	"LUMP_VERTEX_LAYER_DATA",
	"LUMP_PRIMARY_LIGHTS",
	"LUMP_LIGHTGRIDHEADER",
	"LUMP_LIGHTGRIDROWS",
	"LUMP_OBSOLETE_10",
	"LUMP_UNLAYERED_TRIANGLES",
	"LUMP_UNLAYERED_DRAWVERTS",
	"LUMP_UNLAYERED_DRAWINDICES",
	"LUMP_UNLAYERED_CULLGROUPS",
	"LUMP_UNLAYERED_AABBTREES",
	"LUMP_WATERHEADER",
	"LUMP_WATERCELLS",
	"LUMP_WATERCELLDATA",
	"LUMP_BURNABLEHEADER",
	"LUMP_BURNABLECELLS",
	"LUMP_BURNABLECELLDATA",
	"LUMP_SIMPLELIGHTMAPBYTES",
	"LUMP_LODCHAINS",
	"LUMP_LODINFOS",
	"LUMP_LODSURFACES",
	"LUMP_LIGHTREGIONS",
	"LUMP_LIGHTREGION_HULLS",
	"LUMP_LIGHTREGION_AXES",
	"LUMP_WIILIGHTGRID",
	"LUMP_LIGHTGRID2D_LIGHTS"
	"LUMP_LIGHTGRID2D_INDICES"
	"LUMP_LIGHTGRID2D_POINTS"
	"LUMP_LIGHTGRID2D_CELLS"
	"LUMP_LIGHT_CORONAS"
};

static const void *GetLumpData( const BspHeader *header, LumpType type, unsigned int elemSize, unsigned int capacity, unsigned int *count );
static const void *ValidateLumpData( const BspHeader *header, LumpType type, unsigned int length, unsigned int offset, unsigned int elemSize, unsigned int capacity, unsigned int *count );
static unsigned int CopyLump( const BspHeader *header, LumpType type, void *dest, unsigned int elemSize, unsigned int capacity );
static bool LoadBspFileHeader( const char *filename, BspHeader **buffer, bool quiet );
static void CopyLumpReflectionProbes_Version11( const BspHeader *header );
void InitWaterCells( void );
void InitBurnableCells( void );
void LoadBspFileReflectionProbes( const char *filename );
static void SanitizeLayeredMaterialNames( void );
static unsigned int CopyTrianglesLump_Version12( const BspHeader *header, LumpType type, DiskTriangleSoup *out, unsigned int elemSize, unsigned int capacity );
static unsigned int CopyTrianglesLump_Version8( const BspHeader *header, LumpType type, DiskTriangleSoup *out, unsigned int elemSize, unsigned int capacity );
static unsigned int CopyCellsLump_Version21( const BspHeader *header, LumpType type, DiskGfxCell *out, unsigned int elemSize, unsigned int capacity );
static unsigned int CopyCellsLump_Version14( const BspHeader *header, LumpType type, DiskGfxCell *out, unsigned int elemSize, unsigned int capacity );
static unsigned int CopyLeafsLump_Version14( const BspHeader *header, LumpType type, DiskLeaf *out, unsigned int elemSize, unsigned int capacity );
static unsigned int ConvertPrimaryLightsFromVersion14( DiskPrimaryLight_Version16 lights[], unsigned int count );
static unsigned int CopyPrimaryLightsLump_Version16( const BspHeader *header, LumpType type, DiskPrimaryLight *out, unsigned int elemSize, unsigned int capacity );
void LoadBSPFile(const char *filename, int allowOldVersion);
static int BspAlignedPackedCount( int count );
static int BspIntervalItemCount( void );
static int BspIntervalEncodedLength( void );
static void AddLump( BspHeader *header, const void *dataPointers[], LumpType type, const void *data, unsigned int length, unsigned int capacity );
static void AssertTrisValid( const DiskTriangleSoup *triSoups, unsigned int triSoupCount, unsigned int diskVertCount, unsigned short *diskIndices, int diskIndexCount );
void WriteBSPFile( const char *filename, bool useTempFile );
void PrintLumpUsage( const char *name, int count, int bytes, int capacity, float percentPerByte );
void PrintBSPFileSizes(int fileSize);
void StripTrailing( char *e );
epair_t *ParseEpair( const char *key, const char **data_p );
void EPairList_Free( epair_t *list );
int ParseEntity( const char **data_p, entity_t *entityList, int *entityCountPtr );
static void ParseEntities( const char *data, entity_t *entityList, int *entityCountPtr );
void ParseEntities( void );
void UnparseEntities( void );
const entity_t *FindEntityByKeyValue( const entity_t *ents, int entCount, const char *key, const char *value );
static const entity_t *FindOldStaticModelEntity( const entity_t *oldEnts, int oldCount, const entity_t *newEnt );
static void MergeStaticModelLight( const entity_t *oldEnts, int oldCount, entity_t *newEnt );
static void MergeBrushModelOrigin( const entity_t *oldEnts, int oldCount, entity_t *newEnt );
void UnparseEntitiesWithOrigins( void );
void PrintEntity( const entity_t *ent );
void DeleteKey( entity_t *ent, const char *key );
void EPairList_RemoveKey( epair_t **list, const char *key );
void SetKeyValue( entity_t *ent, const char *key, const char *value );
epair_t *EPairList_SetKeyValue( epair_t *list, const char *key, const char *value );
bool EPairList_HasKey( const epair_t *ep, const char *key );
const char *ValueForKey( const epair_t *pair, const char *key );
const char *ValueForKey( const entity_t *ent, const char *key );
int IntForKey( const epair_t *ep, const char *key );
int IntForKey( const entity_t *ent, const char *key );
void GetVectorForKey( const epair_t *ep, const char *key, vec3_t vec );
vec_t FloatForKey( const entity_t *ent, const char *key );
void GetVectorForKey( const entity_t *ent, const char *key, vec3_t vec );
void ConvertBSPFile( const char *srcName, const char *dstName );
void SetFileExtensionRoot( const char *root );
const char *GetBspExtension( void );
const char *GetPrtExtension( void );
const char *GetPolyExtension( void );

void InitWaterCells( void ) {
	numWaterCells = 0;
	waterCells = (DiskWaterCell *)realloc( waterCells, 0 );
	waterHeader.minx = INT_MAX;
	waterHeader.miny = INT_MAX;
	waterHeader.maxx = INT_MIN;
	waterHeader.maxy = INT_MIN;
	waterHeader.materialIndex = 0xFFFF;
}

void InitBurnableCells( void ) {
	numBurnableCells = 0;
	burnableCellDataCount = 0;
	burnableCellData = (DiskBurnableBlock *)realloc( burnableCellData, 0 );
	burnableHeader.minx = INT_MAX;
	burnableHeader.miny = INT_MAX;
	burnableHeader.maxx = INT_MIN;
	burnableHeader.maxy = INT_MIN;
}

static int BspAlignedPackedCount( int count ) {
	return ( ( (count * 3 + 7) >> 3 ) + 3 ) & ~3;
}

static const void *ValidateLumpData( const BspHeader *header, LumpType type, unsigned int length, unsigned int offset, unsigned int elemSize, unsigned int capacity, unsigned int *count ) {
	if ( length % elemSize ) {
		Error( "LoadBspFile: lump %i has odd size (length=%d elemSize=%d)", type, length, elemSize );
	}
	if ( length > capacity ) {
		Error( "LoadBspFile: buffer for lump %i is too small (%i < %i)", type, capacity, length );
	}
	*count = length / elemSize;
	return (const byte *)header + offset;
}

/*
=============
GetLumpData
=============
*/
static const void *GetLumpData( const BspHeader *header, LumpType type, unsigned int elemSize, unsigned int capacity, unsigned int *count ) {
	const lump_t *lump;
	const BspLump *chunk;
	unsigned int offset;

	if ( header->version <= 18 ) {
		lump = &((const dheader_t *)header)->lumps[type];
		if ( type >= HEADER_LUMPS ) {
			*count = 0;
			return NULL;
		}
		return ValidateLumpData( header, type, lump->filelen, lump->fileofs, elemSize, capacity, count );
	}
	offset = offsetof( BspHeader, chunks ) + sizeof( BspLump ) * header->chunkCount;
	for ( unsigned int i = 0; i < header->chunkCount; ++i ) {
		chunk = &header->chunks[i];
		if ( chunk->type == type ) {
			return ValidateLumpData( header, type, chunk->length, offset, elemSize, capacity, count );
		}
		offset += (chunk->length + 3) & ~3u;
	}
	*count = 0;
	return NULL;
}

static unsigned int CopyLump( const BspHeader *header, LumpType type, void *dest, unsigned int elemSize, unsigned int capacity ) {
	unsigned int count;
	const void *data = GetLumpData( header, type, elemSize, capacity, &count );

	if ( count ) {
		memcpy( dest, data, count * elemSize );
	}
	return count;
}

static unsigned int CopyTrianglesLump_Version12( const BspHeader *header, LumpType type, DiskTriangleSoup *out, unsigned int elemSize, unsigned int capacity ) {
	unsigned int count, i;
	const DiskTriangleSoup12 *in = (const DiskTriangleSoup12 *)GetLumpData( header, type, elemSize, capacity, &count );
	if ( !count ) {
		return 0;
	}
	for ( i = 0; i < count; ++i ) {
		const DiskTriangleSoup12 &triSoup = in[i];
		out[i].materialIndex = triSoup.materialIndex;
		out[i].lightmapIndex = triSoup.lightmapIndex;
		out[i].reflectionProbeIndex = triSoup.reflectionProbeIndex;
		out[i].primaryLightIndex = 0;
		out[i].hasPrimaryLightConflict = false;
		out[i].castsSunShadow = true;
		out[i].firstVertexLayerData = triSoup.firstVertexLayerData;
		out[i].firstVertex = triSoup.firstVertex;
		out[i].vertexCount = triSoup.vertexCount;
		out[i].indexCount = triSoup.indexCount;
		out[i].firstIndex = triSoup.firstIndex;
	}
	return count;
}

static unsigned int CopyTrianglesLump_Version8( const BspHeader *header, LumpType type, DiskTriangleSoup *out, unsigned int elemSize, unsigned int capacity ) {
	unsigned int count, i;
	const DiskTriangleSoup8 *in = (const DiskTriangleSoup8 *)GetLumpData( header, type, elemSize, capacity, &count );
	if ( !count ) {
		return 0;
	}
	for ( i = 0; i < count; ++i ) {
		const DiskTriangleSoup8 &triSoup = in[i];
		out[i].materialIndex = triSoup.materialIndex;
		out[i].lightmapIndex = triSoup.lightmapIndex;
		out[i].reflectionProbeIndex = triSoup.reflectionProbeIndex;
		out[i].primaryLightIndex = 0;
		out[i].hasPrimaryLightConflict = false;
		out[i].castsSunShadow = true;
		out[i].firstVertexLayerData = 0;
		out[i].firstVertex = triSoup.firstVertex;
		out[i].vertexCount = triSoup.vertexCount;
		out[i].indexCount = triSoup.indexCount;
		out[i].firstIndex = triSoup.firstIndex;
	}
	return count;
}

static unsigned int CopyCellsLump_Version21( const BspHeader *header, LumpType type, DiskGfxCell *out, unsigned int elemSize, unsigned int capacity ) {
	unsigned int count, i;
	const DiskGfxCell21 *in = (const DiskGfxCell21 *)GetLumpData( header, type, elemSize, capacity, &count );
	if ( !count ) {
		return 0;
	}
	for ( i = 0; i < count; ++i ) {
		const DiskGfxCell21 &cell = in[i];
		Vec3Copy( cell.mins, out[i].mins );
		Vec3Copy( cell.maxs, out[i].maxs );
		out[i].aabbTreeIndex[0] = truncate_cast< unsigned short >( cell.aabbTreeIndex[0] );
		out[i].aabbTreeIndex[1] = truncate_cast< unsigned short >( cell.aabbTreeIndex[1] );
		out[i].firstPortal = cell.firstPortal;
		out[i].portalCount = cell.portalCount;
		out[i].firstCullGroup = cell.firstCullGroup;
		out[i].cullGroupCount = cell.cullGroupCount;
		memset( out[i].reflectionProbes, 0, sizeof( out[i].reflectionProbes ) );
		out[i].reflectionProbeCount = 1;
	}
	return count;
}

static unsigned int CopyCellsLump_Version14( const BspHeader *header, LumpType type, DiskGfxCell *out, unsigned int elemSize, unsigned int capacity ) {
	unsigned int count, i;
	const DiskGfxCell14 *in = (const DiskGfxCell14 *)GetLumpData( header, type, elemSize, capacity, &count );
	if ( !count ) {
		return 0;
	}
	for ( i = 0; i < count; ++i ) {
		const DiskGfxCell14 &cell = in[i];
		Vec3Copy( cell.mins, out[i].mins );
		Vec3Copy( cell.maxs, out[i].maxs );
		out[i].aabbTreeIndex[0] = truncate_cast< unsigned short >( cell.aabbTreeIndex );
		out[i].aabbTreeIndex[1] = 65535;
		out[i].firstPortal = cell.firstPortal;
		out[i].portalCount = cell.portalCount;
		out[i].firstCullGroup = cell.firstCullGroup;
		out[i].cullGroupCount = cell.cullGroupCount;
		memset( out[i].reflectionProbes, 0, sizeof( out[i].reflectionProbes ) );
	}
	return count;
}

static unsigned int CopyLeafsLump_Version14( const BspHeader *header, LumpType type, DiskLeaf *out, unsigned int elemSize, unsigned int capacity ) {
	unsigned int count, i;
	const dleaf_t *leafPtr;
	const dleaf_t *in = (const dleaf_t *)GetLumpData( header, type, elemSize, capacity, &count );
	if ( !count ) {
		return 0;
	}
	for ( i = 0; i < count; ++i ) {
		leafPtr = &in[i];
		out[i].cluster = leafPtr->cluster;
		out[i].firstCollAabbIndex = leafPtr->firstCollAabbIndex;
		out[i].collAabbCount = leafPtr->collAabbCount;
		out[i].firstLeafBrush = leafPtr->firstLeafBrush;
		out[i].leafBrushCount = leafPtr->numLeafBrushes;
		out[i].cellIndex = leafPtr->cellIndex;
	}
	return count;
}

static bool LoadBspFileHeader( const char *filename, BspHeader **buffer, bool quiet ) {
	if ( LoadFile( filename, (void **)buffer ) < 0 ) {
		if ( !quiet ) {
			Error( "Could not load file '%s'\n", filename );
		}
		return false;
	}
	if ( (*buffer)->ident != BSP_IDENT ) {
		free( *buffer );
		if ( !quiet ) {
			Error( "%s is not a IBSP file", filename );
		}
		return false;
	}
	return true;
}

static void CopyLumpReflectionProbes_Version11( const BspHeader *header ) {
	unsigned int i;
	const DiskReflectionProbe11 *in = (const DiskReflectionProbe11 *)
		GetLumpData( header, LUMP_REFLECTION_PROBES, sizeof( DiskReflectionProbe11 ), 4, &numReflectionProbes );
	if ( numReflectionProbes > MAX_MAP_REFLECTION_PROBES ) {
		Error( "Map has too many reflection probes %d > %d", numReflectionProbes, MAX_MAP_REFLECTION_PROBES );
	}
	for ( i = 0; i < numReflectionProbes; ++i ) {
		memcpy( reflectionProbes[i].origin, in[i].origin, sizeof( in[i].origin ) );
		memcpy( reflectionProbes[i].pixels, in[i].pixels, sizeof( in[i].pixels ) );
		reflectionProbes[i].name[0] = 0;
	}
}

void LoadBspFileReflectionProbes( const char *filename ) {
	BspHeader *header;

	if ( !LoadBspFileHeader( filename, &header, true ) ) {
		numReflectionProbes = 0;
		return;
	}
	if ( header->version <= 7 ) {
		numReflectionProbes = 0;
	} else if ( header->version <= 11 ) {
		CopyLumpReflectionProbes_Version11( header );
	} else {
		numReflectionProbes = CopyLump( header, LUMP_REFLECTION_PROBES, reflectionProbes, sizeof( reflectionProbes[0] ), sizeof( reflectionProbes ) );
	}
	free( header );
}

static void SanitizeLayeredMaterialNames( void ) {
	int materialIndex;
	char *name;
	int from, to;

	for ( materialIndex = 0; materialIndex < numShaders; ++materialIndex ) {
		name = dshaders[materialIndex].material;
		if ( name[0] != '*' ) {
			continue;
		}
		from = 0;
		to = 0;
		do {
			do {
				++to;
				++from;
				name[to] = name[from];
			} while ( isdigit( name[from] ) );
			to += name[from] == 'n';
			from += 7;
			assert( name[from] == '_' || name[from] == '\0' );
			name[to] = name[from];
		} while ( name[to] );
	}
}

static unsigned int ConvertPrimaryLightsFromVersion14( DiskPrimaryLight_Version16 lights[], unsigned int count ) {
	for ( unsigned int i = count; i > 0; --i ) {
		lights[i] = lights[i - 1];
		++lights[i].type;
	}
	memset( lights, 0, sizeof( DiskPrimaryLight ) );
	sanityCheck( lights[0].type == GFX_LIGHT_TYPE_NONE );
	for ( unsigned int i = 0; i < (unsigned int)diskTriSoupCount[0]; ++i ) {
		if ( diskTriSoups[0][i].primaryLightIndex == 255 ) {
			diskTriSoups[0][i].primaryLightIndex = 0;
		} else {
			++diskTriSoups[0][i].primaryLightIndex;
		}
	}
	return count + 1;
}

template< typename T >
static void LoadLodLump( const BspHeader *header, LumpType type, T **data, unsigned int *count ) {
	unsigned int bytes;

	GetLumpData( header, type, sizeof( T ), INT_MAX, count );
	bytes = *count * sizeof( T );
	*data = (T *)realloc( *data, bytes );
	*count = CopyLump( header, type, *data, sizeof( T ), bytes );
}

void LoadBSPFile(const char *filename, int allowOldVersion)
{
	BspHeader *header;
	LoadBspFileHeader(filename, &header, false);
	if (header->version < 6)
		Error("%s is version %i, but %i is the oldest supported version", filename, header->version, 6);
	if (header->version > BSP_VERSION)
		Error("%s is version %i, but the compiler uses older version %i", filename, header->version, BSP_VERSION);
	if (header->version != BSP_VERSION && !allowOldVersion)
		Error("bsp is version %i, not %i - recompile to fix", header->version, BSP_VERSION);
	numShaders = CopyLump(header, LUMP_MATERIALS, dshaders, sizeof(dshaders[0]), sizeof(dshaders));
	if (header->version < 10)
		SanitizeLayeredMaterialNames();
	if (header->version >= 7)
		numLightBytes = CopyLump(header, LUMP_LIGHTBYTES, lightBytes, 1, sizeof(lightBytes));
	else
		numLightBytes = 0;
	numSimpleLightmapBytes = CopyLump(header, LUMP_SIMPLELIGHTMAPBYTES, simpleLightmapBytes, 1, sizeof(simpleLightmapBytes));
	if (header->version < 16)
	{
		lightGridRowDataUsed = 0;
		lightGridEntryCount = 0;
		lightGridColorCount = 0;
	}
	else
	{
		CopyLump(header, LUMP_LIGHTGRIDHEADER, &lightGridHeader, 1, sizeof(lightGridHeader));
		lightGridRowDataUsed = CopyLump(header, LUMP_LIGHTGRIDROWS, lightGridRowData, 1, sizeof(lightGridRowData));
		lightGridEntryCount = CopyLump(header, LUMP_LIGHTGRIDENTRIES, lightGridEntries, sizeof(lightGridEntries[0]), sizeof(lightGridEntries));
		lightGridColorCount = CopyLump(header, LUMP_LIGHTGRIDCOLORS, lightGridColors, sizeof(lightGridColors[0]), sizeof(lightGridColors));
	}
	numplanes = CopyLump(header, LUMP_PLANES, dplanes, sizeof(dplanes[0]), sizeof(dplanes));
	numbrushsides = CopyLump(header, LUMP_BRUSHSIDES, dbrushsides, sizeof(dbrushsides[0]), sizeof(dbrushsides));
	uint sideCount = CopyLump(header, LUMP_BRUSHSIDEEDGECOUNTS, dbrushsideEdgeCounts, 1, sizeof(dbrushsideEdgeCounts));
	if (numbrushsides != sideCount)
		Error("Number of brush side edge counts does not equal the number of brush sides");
	numbrushedges = CopyLump(header, LUMP_BRUSHEDGES, dbrushedges, 1, sizeof(dbrushedges));
	numbrushverts = CopyLump(header, LUMP_BRUSHVERTS, dbrushverts, sizeof(dbrushverts[0]), sizeof(dbrushverts));
	CopyLump(header, LUMP_BRUSHVERTSCOUNTS, dbrushvertsCounts, 1, sizeof(dbrushvertsCounts));
	numbrushes = CopyLump(header, LUMP_BRUSHES, dbrushes, sizeof(dbrushes[0]), sizeof(dbrushes));
	numuinds = CopyLump(header, LUMP_UINDS, duinds, sizeof(duinds[0]), sizeof(duinds));
	if (header->version <= 8)
		diskTriSoupCount[0] = CopyTrianglesLump_Version8(header, LUMP_TRIANGLES, diskTriSoups[0], sizeof(diskTriSoups[0][0]), sizeof(diskTriSoups[0]));
	else if (header->version <= 12)
		diskTriSoupCount[0] = CopyTrianglesLump_Version12(header, LUMP_TRIANGLES, diskTriSoups[0], sizeof(diskTriSoups[0][0]), sizeof(diskTriSoups[0]));
	else
		diskTriSoupCount[0] = CopyLump(header, LUMP_TRIANGLES, diskTriSoups[0], sizeof(diskTriSoups[0][0]), sizeof(diskTriSoups[0]));
	diskTriSoupCount[1] = CopyLump(header, LUMP_UNLAYERED_TRIANGLES, diskTriSoups[1], sizeof(diskTriSoups[1][0]), sizeof(diskTriSoups[1]));
	diskVertCount[0] = CopyLump(header, LUMP_DRAWVERTS, diskGfxVertices[0], sizeof(diskGfxVertices[0][0]), sizeof(diskGfxVertices[0]));
	diskVertCount[1] = CopyLump(header, LUMP_UNLAYERED_DRAWVERTS, diskGfxVertices[1], sizeof(diskGfxVertices[1][0]), sizeof(diskGfxVertices[1]));
	// Layered draw indices have a 2 MB input limit.
	drawIndexCount[0] = CopyLump(header, LUMP_DRAWINDICES, drawIndexes[0], sizeof(drawIndexes[0][0]), MAX_MAP_LAYERED_DRAW_INDICES * sizeof(drawIndexes[0][0]));
	drawIndexCount[1] = CopyLump(header, LUMP_UNLAYERED_DRAWINDICES, drawIndexes[1], sizeof(drawIndexes[1][0]), sizeof(drawIndexes[1]));
	numCullGroups = CopyLump(header, LUMP_CULLGROUPS, cullGroups[0], sizeof(cullGroups[0][0]), sizeof(cullGroups[0]));
	uint unlayeredCount = CopyLump(header, LUMP_UNLAYERED_CULLGROUPS, cullGroups[1], sizeof(cullGroups[1][0]), sizeof(cullGroups[1]));
	assert(unlayeredCount == numCullGroups || unlayeredCount == 0);
	numCullGroupIndexes = CopyLump(header, LUMP_CULLGROUPINDICES, cullGroupIndexes, sizeof(cullGroupIndexes[0]), sizeof(cullGroupIndexes));
	numPortalVerts = CopyLump(header, LUMP_PORTALVERTS, dportalVerts, sizeof(dportalVerts[0]), sizeof(dportalVerts));
	diskAabbTreeCount[0] = CopyLump(header, LUMP_AABBTREES, diskAabbTrees[0], sizeof(diskAabbTrees[0][0]), sizeof(diskAabbTrees[0]));
	diskAabbTreeCount[1] = CopyLump(header, LUMP_UNLAYERED_AABBTREES, diskAabbTrees[1], sizeof(diskAabbTrees[1][0]), sizeof(diskAabbTrees[1]));
	if (header->version <= 14)
		numCells = CopyCellsLump_Version14(header, LUMP_CELLS, dcells, sizeof(dcells[0]), sizeof(dcells));
	else if (header->version <= 21)
		numCells = CopyCellsLump_Version21(header, LUMP_CELLS, dcells, sizeof(dcells[0]), sizeof(dcells));
	else
		numCells = CopyLump(header, LUMP_CELLS, dcells, sizeof(dcells[0]), sizeof(dcells));
	numPortals = CopyLump(header, LUMP_PORTALS, dportals, sizeof(dportals[0]), sizeof(dportals));
	numnodes = CopyLump(header, LUMP_NODES, dnodes, sizeof(dnodes[0]), sizeof(dnodes));
	if (header->version <= 14)
		numleafs = CopyLeafsLump_Version14(header, LUMP_LEAFS, dleafs, sizeof(dleafs[0]), sizeof(dleafs));
	else
		numleafs = CopyLump(header, LUMP_LEAFS, dleafs, sizeof(dleafs[0]), sizeof(dleafs));
	numleafbrushes = CopyLump(header, LUMP_LEAFBRUSHES, dleafbrushes, sizeof(dleafbrushes[0]), sizeof(dleafbrushes));
	numleafsurfaces = CopyLump(header, LUMP_LEAFSURFACES, dleafsurfaces, sizeof(dleafsurfaces[0]), sizeof(dleafsurfaces));
	collisionVertCount = CopyLump(header, LUMP_COLLISIONVERTS, collisionVerts, sizeof(collisionVerts[0]), sizeof(collisionVerts));
	collisionTriCount = CopyLump(header, LUMP_COLLISIONTRIS, collisionTris, 3 * sizeof(collisionTris[0]), sizeof(collisionTris));
	CopyLump(header, LUMP_COLLISIONEDGEWALKABLE, collisionTriEdgeIsWalkable, 1, sizeof(collisionTriEdgeIsWalkable));
	collisionBorderCount = CopyLump(header, LUMP_COLLISIONBORDERS, collisionBorders, sizeof(collisionBorders[0]), sizeof(collisionBorders));
	collisionPartCount = CopyLump(header, LUMP_COLLISIONPARTITIONS, collisionParts, sizeof(collisionParts[0]), sizeof(collisionParts));
	collisionAabbCount = CopyLump(header, LUMP_COLLISIONAABBS, collisionAabbs, sizeof(collisionAabbs[0]), sizeof(collisionAabbs));
	diskBrushModelCount = CopyLump(header, LUMP_MODELS, diskBrushModels, sizeof(diskBrushModels[0]), sizeof(diskBrushModels));
	numVisBytes = CopyLump(header, LUMP_VISIBILITY, visBytes, 1, sizeof(visBytes));
	entdatasize = CopyLump(header, LUMP_ENTITIES, dEntstring, 1, sizeof(dEntstring));
	if (header->version <= 13)
	{
		primaryLightCount = 2;
		primaryLights[1].type = GFX_LIGHT_TYPE_DIR;
		Vec3Set( primaryLights[1].dir, 0.0f, 0.0f, 1.0f );
	}
	else if (header->version <= 16)
		primaryLightCount = CopyPrimaryLightsLump_Version16(header, LUMP_PRIMARY_LIGHTS, primaryLights, sizeof(primaryLights[0]), sizeof(primaryLights));
	else
		primaryLightCount = CopyLump(header, LUMP_PRIMARY_LIGHTS, primaryLights, sizeof(primaryLights[0]), sizeof(primaryLights));
	lightRegionCount = CopyLump(header, LUMP_LIGHTREGIONS, lightRegions, 1, sizeof(lightRegions));
	lightRegionHullCount = CopyLump(header, LUMP_LIGHTREGION_HULLS, lightRegionHulls, sizeof(lightRegionHulls[0]), sizeof(lightRegionHulls));
	lightRegionAxisCount = CopyLump(header, LUMP_LIGHTREGION_AXES, lightRegionAxes, sizeof(lightRegionAxes[0]), sizeof(lightRegionAxes));
	pathSize = CopyLump(header, LUMP_PATHCONNECTIONS, dpaths, 1, sizeof(dpaths));
	if (header->version <= 7)
		numReflectionProbes = 0;
	else if (header->version <= 11)
		CopyLumpReflectionProbes_Version11(header);
	else
		numReflectionProbes = CopyLump(header, LUMP_REFLECTION_PROBES, reflectionProbes, sizeof(reflectionProbes[0]), sizeof(reflectionProbes));
	if (header->version >= 9)
		diskVertLayerDataUsed = CopyLump(header, LUMP_VERTEX_LAYER_DATA, diskVertLayerData, 1, sizeof(diskVertLayerData));
	else
		diskVertLayerDataUsed = 0;
	if (header->version >= 27)
	{
		CopyLump(header, LUMP_WATERHEADER, &waterHeader, 1, sizeof(waterHeader));
		GetLumpData(header, LUMP_WATERCELLS, sizeof(waterCells[0]), INT_MAX, (unsigned int *)&numWaterCells);
		unsigned int bytes = numWaterCells * sizeof(waterCells[0]);
		waterCells = (DiskWaterCell *)realloc(waterCells, bytes);
		CopyLump(header, LUMP_WATERCELLS, waterCells, sizeof(waterCells[0]), bytes);
	}
	else
		InitWaterCells();
	if (header->version >= 24)
	{
		CopyLump(header, LUMP_BURNABLEHEADER, &burnableHeader, 1, sizeof(burnableHeader));
		numBurnableCells = CopyLump(header, LUMP_BURNABLECELLS, burnableCells, sizeof(burnableCells[0][0]), sizeof(burnableCells));
		GetLumpData(header, LUMP_BURNABLECELLDATA, sizeof(burnableCellData[0]), INT_MAX, &burnableCellDataCount);
		unsigned int bytes = burnableCellDataCount * sizeof(burnableCellData[0]);
		burnableCellData = (DiskBurnableBlock *)realloc(burnableCellData, bytes);
		burnableCellDataCount = CopyLump(header, LUMP_BURNABLECELLDATA, burnableCellData, sizeof(burnableCellData[0]), bytes);
	}
	else
		InitBurnableCells();
	if (header->version >= 23)
	{
		LoadLodLump(header, LUMP_LODCHAINS, &diskLodChains, &numLodChains);
		LoadLodLump(header, LUMP_LODINFOS, &diskLodInfos, &numLodInfos);
		LoadLodLump(header, LUMP_LODSURFACES, &diskLodSurfaces, &numLodSurfaces);
	}
	else
	{
		numLodChains = 0;
		numLodInfos = 0;
		numLodSurfaces = 0;
	}
	if (header->version >= 25)
	{
		unsigned int count;
		GetLumpData(header, LUMP_WIILIGHTGRID, 1, INT_MAX, &count);
		if (count)
			Error("Not supporting old wii lightgrid lump (%d) - must re-BSP", LUMP_WIILIGHTGRID);
	}
	if (header->version >= 26)
	{
		numLightGrid2dLights = CopyLump(header, LUMP_LIGHTGRID2D_LIGHTS, lightGrid2dLights, 32, sizeof(lightGrid2dLights));
		numLightGrid2dIndices = CopyLump(header, LUMP_LIGHTGRID2D_INDICES, lightGrid2dIndices, 8, sizeof(lightGrid2dIndices));
		numLightGrid2dPoints = CopyLump(header, LUMP_LIGHTGRID2D_POINTS, lightGrid2dPoints, 24, sizeof(lightGrid2dPoints));
		numLightGrid2dCells = CopyLump(header, LUMP_LIGHTGRID2D_CELLS, lightGrid2dCells, 56, sizeof(lightGrid2dCells));
	}
	else
	{
		numLightGrid2dLights = 0;
		numLightGrid2dIndices = 0;
		numLightGrid2dPoints = 0;
		numLightGrid2dCells = 0;
	}
	if (header->version >= 30)
		numLightCoronas = CopyLump(header, LUMP_LIGHT_CORONAS, lightCoronas, sizeof(lightCoronas[0]), sizeof(lightCoronas));
	else
		numLightCoronas = 0;
	free(header);
}

static unsigned int CopyPrimaryLightsLump_Version16( const BspHeader *header, LumpType type, DiskPrimaryLight *out, unsigned int elemSize, unsigned int capacity ) {
	int lightIndex;
	DiskPrimaryLight_Version16 diskLights[MAX_MAP_PRIMARY_LIGHTS];
	int diskLightCount = CopyLump( header, type, diskLights, sizeof( diskLights[0] ), sizeof( diskLights ) );

	if ( header->version <= 14 ) {
		diskLightCount = ConvertPrimaryLightsFromVersion14( diskLights, diskLightCount );
	}
	for ( lightIndex = 0; lightIndex < diskLightCount; ++lightIndex ) {
		out[lightIndex].type = diskLights[lightIndex].type;
		out[lightIndex].canUseShadowMap = 0;
		Vec3Copy( diskLights[lightIndex].color, out[lightIndex].color );
		Vec3Copy( diskLights[lightIndex].dir, out[lightIndex].dir );
		Vec3Copy( diskLights[lightIndex].origin, out[lightIndex].origin );
		out[lightIndex].radius = diskLights[lightIndex].radius;
		out[lightIndex].cosHalfFovOuter = diskLights[lightIndex].cosHalfFovOuter;
		out[lightIndex].cosHalfFovInner = diskLights[lightIndex].cosHalfFovInner;
		out[lightIndex].exponent = diskLights[lightIndex].exponent;
		out[lightIndex].rotationLimit = 1.0f;
		out[lightIndex].translationLimit = 0.0f;
		strcpy( out[lightIndex].defName, diskLights[lightIndex].defName );
	}
	return diskLightCount;
}

static int BspIntervalItemCount( void ) {
	return lightGridHeader.maxs[lightGridHeader.rowAxis] + 1 - lightGridHeader.mins[lightGridHeader.rowAxis];
}

static int BspIntervalEncodedLength( void ) {
	return sizeof( lightGridHeader.rowDataStart[0] ) * BspIntervalItemCount() + offsetof( LightGridHeader, rowDataStart );
}

static void AddLump( BspHeader *header, const void *dataPointers[], LumpType type, const void *data, unsigned int length, unsigned int capacity ) {
	if ( !length ) {
		return;
	}
	if ( capacity != ~0u && capacity < length && capacity != sizeof( void * ) ) {
		printf( "Adding Lump %s wont fit %d into %d bytes\n", LumpType_strings[type], length, capacity );
		exit( 0 );
	}
	header->chunks[header->chunkCount].type = type;
	header->chunks[header->chunkCount].length = length;
	dataPointers[header->chunkCount] = data;
	++header->chunkCount;
}

static void AssertTrisValid( const DiskTriangleSoup *triSoups, unsigned int triSoupCount, unsigned int diskVertCount, unsigned short *diskIndices, int diskIndexCount ) {
	for ( unsigned int triSoupIter = 0; triSoupIter < triSoupCount; ++triSoupIter ) {
		assertMsg( triSoups[triSoupIter].firstVertex + triSoups[triSoupIter].vertexCount <= diskVertCount, "%i, %i", triSoups[triSoupIter].firstVertex + triSoups[triSoupIter].vertexCount, diskVertCount );
		assertMsg( triSoups[triSoupIter].firstIndex + triSoups[triSoupIter].indexCount <= diskIndexCount, "%i, %i", triSoups[triSoupIter].firstIndex + triSoups[triSoupIter].indexCount, diskIndexCount );
		for ( unsigned int indexIter = 0; indexIter < triSoups[triSoupIter].indexCount; ++indexIter ) {
			bcassert( diskIndices[triSoups[triSoupIter].firstIndex + indexIter], triSoups[triSoupIter].vertexCount );
		}
	}
}

void WriteBSPFile( const char *filename, bool useTempFile ) {
	BspHeader headerStorage, *header;
	const void *lumpPtrs[BSP_CHUNK_LIMIT];
	unsigned int pad;
	unsigned int slot, padCount;
	char tempName[1024];
	FILE *f, *tempFile;
	DWORD attributes;

	if ( numnodes != (short)numnodes ) {
		Error( "numnodes is %d, exceeds limit of %d.\n"
			"Blocksize is a possible cause, try increasing it (0 will set it as large as possible).\n"
			"Also, you might try making geometry detail.\n", numnodes, SHRT_MAX );
	}
	header = &headerStorage;
	memset( header, 0, sizeof( headerStorage ) );
	f = fopen( filename, "wb" );
	if ( !f ) {
		char text[1024];
		attributes = GetFileAttributesA( filename );
		if ( attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_READONLY) ) {
			Error( "could not open '%s' for writing\n", filename );
		}
		sprintf( text, "could not open '%s' for writing; replace read-only file?", filename );
		if ( MessageBoxA( GetActiveWindow(), text, "OUTPUT FILE IS READ ONLY", MB_OKCANCEL | MB_ICONQUESTION ) != IDOK ) {
			return;
		}
		SetFileAttributesA( filename, attributes & ~FILE_ATTRIBUTE_READONLY );
		f = fopen( filename, "wb" );
		if ( !f ) {
			Error( "could not open '%s' for writing\n", filename );
		}
	}
	if ( useTempFile ) {
		sprintf( tempName, "%s.tmp", filename );
		tempFile = fopen( tempName, "wb" );
		if ( !tempFile ) {
			attributes = GetFileAttributesA( tempName );
			if ( attributes & FILE_ATTRIBUTE_READONLY ) {
				SetFileAttributesA( tempName, attributes & ~FILE_ATTRIBUTE_READONLY );
			}
			tempFile = fopen( tempName, "wb" );
		}
		if ( !tempFile ) {
			useTempFile = false;
		} else {
			fclose( f );
		}
	}
	header->ident = LittleLong( BSP_IDENT );
	header->version = LittleLong( BSP_VERSION );
	header->chunkCount = 0;
	AssertTrisValid( diskTriSoups[0], diskTriSoupCount[0], diskVertCount[0], drawIndexes[0], drawIndexCount[0] );
	AssertTrisValid( diskTriSoups[1], diskTriSoupCount[1], diskVertCount[1], drawIndexes[1], drawIndexCount[1] );
	AddLump(header, lumpPtrs, LUMP_MATERIALS, dshaders, numShaders * sizeof(dshaders[0]), sizeof(dshaders));
	AddLump(header, lumpPtrs, LUMP_LIGHTBYTES, lightBytes, numLightBytes, sizeof(lightBytes));
	AddLump(header, lumpPtrs, LUMP_LIGHTGRIDHEADER, &lightGridHeader, BspIntervalEncodedLength(), ~0u);
	AddLump(header, lumpPtrs, LUMP_LIGHTGRIDROWS, lightGridRowData, lightGridRowDataUsed, sizeof(lightGridRowData));
	AddLump(header, lumpPtrs, LUMP_LIGHTGRIDENTRIES, lightGridEntries, lightGridEntryCount * sizeof(lightGridEntries[0]), sizeof(lightGridEntries));
	AddLump(header, lumpPtrs, LUMP_LIGHTGRIDCOLORS, lightGridColors, lightGridColorCount * sizeof(lightGridColors[0]), sizeof(lightGridColors));
	AddLump(header, lumpPtrs, LUMP_PLANES, dplanes, numplanes * sizeof(dplanes[0]), sizeof(dplanes));
	AddLump(header, lumpPtrs, LUMP_BRUSHSIDES, dbrushsides, numbrushsides * sizeof(dbrushsides[0]), sizeof(dbrushsides));
	AddLump(header, lumpPtrs, LUMP_BRUSHSIDEEDGECOUNTS, dbrushsideEdgeCounts, numbrushsides, sizeof(dbrushsideEdgeCounts));
	AddLump(header, lumpPtrs, LUMP_BRUSHEDGES, dbrushedges, numbrushedges, sizeof(dbrushedges));
	AddLump(header, lumpPtrs, LUMP_BRUSHVERTS, dbrushverts, numbrushverts * sizeof(dbrushverts[0]), sizeof(dbrushverts));
	AddLump(header, lumpPtrs, LUMP_BRUSHVERTSCOUNTS, dbrushvertsCounts, numbrushes, sizeof(dbrushvertsCounts));
	AddLump(header, lumpPtrs, LUMP_BRUSHES, dbrushes, numbrushes * sizeof(dbrushes[0]), sizeof(dbrushes));
	AddLump(header, lumpPtrs, LUMP_UINDS, duinds, numuinds * sizeof(duinds[0]), sizeof(duinds));
	AddLump(header, lumpPtrs, LUMP_TRIANGLES, diskTriSoups[0], diskTriSoupCount[0] * sizeof(diskTriSoups[0][0]), sizeof(diskTriSoups[0]));
	AddLump(header, lumpPtrs, LUMP_DRAWVERTS, diskGfxVertices[0], diskVertCount[0] * sizeof(diskGfxVertices[0][0]), sizeof(diskGfxVertices[0]));
	AddLump(header, lumpPtrs, LUMP_VERTEX_LAYER_DATA, diskVertLayerData, diskVertLayerDataUsed, sizeof(diskVertLayerData));
	AddLump(header, lumpPtrs, LUMP_DRAWINDICES, drawIndexes[0], drawIndexCount[0] * sizeof(drawIndexes[0][0]), sizeof(drawIndexes[0]));
	AddLump(header, lumpPtrs, LUMP_CULLGROUPS, cullGroups[0], sizeof(cullGroups[0][0]) * numCullGroups, sizeof(cullGroups[0]));
	AddLump(header, lumpPtrs, LUMP_CULLGROUPINDICES, cullGroupIndexes, sizeof(cullGroupIndexes[0]) * numCullGroupIndexes, sizeof(cullGroupIndexes));
	AddLump(header, lumpPtrs, LUMP_PORTALVERTS, dportalVerts, sizeof(dportalVerts[0]) * numPortalVerts, sizeof(dportalVerts));
	AddLump(header, lumpPtrs, LUMP_AABBTREES, diskAabbTrees[0], sizeof(diskAabbTrees[0][0]) * diskAabbTreeCount[0], sizeof(diskAabbTrees[0]));
	AddLump(header, lumpPtrs, LUMP_CELLS, dcells, numCells * sizeof(dcells[0]), sizeof(dcells));
	AddLump(header, lumpPtrs, LUMP_PORTALS, dportals, sizeof(dportals[0]) * numPortals, sizeof(dportals));
	AddLump(header, lumpPtrs, LUMP_NODES, dnodes, numnodes * sizeof(dnodes[0]), sizeof(dnodes));
	AddLump(header, lumpPtrs, LUMP_LEAFS, dleafs, numleafs * sizeof(dleafs[0]), sizeof(dleafs));
	AddLump(header, lumpPtrs, LUMP_LEAFBRUSHES, dleafbrushes, numleafbrushes * sizeof(dleafbrushes[0]), sizeof(dleafbrushes));
	AddLump(header, lumpPtrs, LUMP_LEAFSURFACES, dleafsurfaces, sizeof(dleafsurfaces[0]) * numleafsurfaces, sizeof(dleafsurfaces));
	AddLump(header, lumpPtrs, LUMP_COLLISIONVERTS, collisionVerts, sizeof(collisionVerts[0]) * collisionVertCount, sizeof(collisionVerts));
	AddLump(header, lumpPtrs, LUMP_COLLISIONTRIS, collisionTris, 3 * (collisionTriCount * sizeof(collisionTris[0])), sizeof(collisionTris));
	AddLump(header, lumpPtrs, LUMP_COLLISIONEDGEWALKABLE, collisionTriEdgeIsWalkable, BspAlignedPackedCount(collisionTriCount), sizeof(collisionTriEdgeIsWalkable));
	AddLump(header, lumpPtrs, LUMP_COLLISIONBORDERS, collisionBorders, sizeof(collisionBorders[0]) * collisionBorderCount, sizeof(collisionBorders));
	AddLump(header, lumpPtrs, LUMP_COLLISIONPARTITIONS, collisionParts, sizeof(collisionParts[0]) * collisionPartCount, sizeof(collisionParts));
	AddLump(header, lumpPtrs, LUMP_COLLISIONAABBS, collisionAabbs, sizeof(collisionAabbs[0]) * collisionAabbCount, sizeof(collisionAabbs));
	AddLump(header, lumpPtrs, LUMP_MODELS, diskBrushModels, diskBrushModelCount * sizeof(diskBrushModels[0]), sizeof(diskBrushModels));
	AddLump(header, lumpPtrs, LUMP_VISIBILITY, visBytes, numVisBytes, sizeof(visBytes));
	AddLump(header, lumpPtrs, LUMP_ENTITIES, dEntstring, entdatasize, sizeof(dEntstring));
	AddLump(header, lumpPtrs, LUMP_PRIMARY_LIGHTS, primaryLights, primaryLightCount * sizeof(primaryLights[0]), sizeof(primaryLights));
	AddLump(header, lumpPtrs, LUMP_LIGHTREGIONS, lightRegions, lightRegionCount, sizeof(lightRegions));
	AddLump(header, lumpPtrs, LUMP_LIGHTREGION_HULLS, lightRegionHulls, lightRegionHullCount * sizeof(lightRegionHulls[0]), sizeof(lightRegionHulls));
	AddLump(header, lumpPtrs, LUMP_LIGHTREGION_AXES, lightRegionAxes, sizeof(lightRegionAxes[0]) * lightRegionAxisCount, sizeof(lightRegionAxes));
	AddLump(header, lumpPtrs, LUMP_UNLAYERED_TRIANGLES, diskTriSoups[1], sizeof(diskTriSoups[1][0]) * diskTriSoupCount[1], sizeof(diskTriSoups[1]));
	AddLump(header, lumpPtrs, LUMP_UNLAYERED_DRAWVERTS, diskGfxVertices[1], sizeof(diskGfxVertices[1][0]) * diskVertCount[1], sizeof(diskGfxVertices[1]));
	AddLump(header, lumpPtrs, LUMP_UNLAYERED_DRAWINDICES, drawIndexes[1], sizeof(drawIndexes[1][0]) * drawIndexCount[1], sizeof(drawIndexes[1]));
	AddLump(header, lumpPtrs, LUMP_UNLAYERED_CULLGROUPS, cullGroups[1], sizeof(cullGroups[1][0]) * numCullGroups, sizeof(cullGroups[1]));
	AddLump(header, lumpPtrs, LUMP_UNLAYERED_AABBTREES, diskAabbTrees[1], sizeof(diskAabbTrees[1][0]) * diskAabbTreeCount[1], sizeof(diskAabbTrees[1]));
	if ( pathSize > 0 ) {
		AddLump( header, lumpPtrs, LUMP_PATHCONNECTIONS, dpaths, pathSize, sizeof(dpaths) );
	}
	AddLump(header, lumpPtrs, LUMP_REFLECTION_PROBES, reflectionProbes, numReflectionProbes * sizeof(reflectionProbes[0]), sizeof(reflectionProbes));
	AddLump(header, lumpPtrs, LUMP_WATERHEADER, &waterHeader, sizeof(waterHeader), sizeof(waterHeader));
	AddLump(header, lumpPtrs, LUMP_WATERCELLS, waterCells, numWaterCells * sizeof(waterCells[0]), sizeof(waterCells));
	AddLump(header, lumpPtrs, LUMP_BURNABLEHEADER, &burnableHeader, sizeof(burnableHeader), sizeof(burnableHeader));
	AddLump(header, lumpPtrs, LUMP_BURNABLECELLS, burnableCells, numBurnableCells * sizeof(burnableCells[0][0]), sizeof(burnableCells));
	AddLump(header, lumpPtrs, LUMP_BURNABLECELLDATA, burnableCellData, burnableCellDataCount * sizeof(burnableCellData[0]), sizeof(burnableCellData));
	AddLump(header, lumpPtrs, LUMP_SIMPLELIGHTMAPBYTES, simpleLightmapBytes, numSimpleLightmapBytes, sizeof(simpleLightmapBytes));
	AddLump(header, lumpPtrs, LUMP_LODCHAINS, diskLodChains, numLodChains * sizeof(diskLodChains[0]), sizeof(diskLodChains));
	AddLump(header, lumpPtrs, LUMP_LODINFOS, diskLodInfos, numLodInfos * sizeof(diskLodInfos[0]), sizeof(diskLodInfos));
	AddLump(header, lumpPtrs, LUMP_LODSURFACES, diskLodSurfaces, numLodSurfaces * sizeof(diskLodSurfaces[0]), sizeof(diskLodSurfaces));
	AddLump(header, lumpPtrs, LUMP_LIGHTGRID2D_LIGHTS, lightGrid2dLights, 32 * numLightGrid2dLights, sizeof(lightGrid2dLights));
	AddLump(header, lumpPtrs, LUMP_LIGHTGRID2D_INDICES, lightGrid2dIndices, 8 * numLightGrid2dIndices, sizeof(lightGrid2dIndices));
	AddLump(header, lumpPtrs, LUMP_LIGHTGRID2D_POINTS, lightGrid2dPoints, 24 * numLightGrid2dPoints, sizeof(lightGrid2dPoints));
	AddLump(header, lumpPtrs, LUMP_LIGHTGRID2D_CELLS, lightGrid2dCells, 56 * numLightGrid2dCells, sizeof(lightGrid2dCells));
	AddLump(header, lumpPtrs, LUMP_LIGHT_CORONAS, lightCoronas, numLightCoronas * sizeof(lightCoronas[0]), sizeof(lightCoronas));
	if ( useTempFile )
		SafeWrite( tempFile, header, offsetof( BspHeader, chunks ) + sizeof( BspLump ) * header->chunkCount );
	else
		SafeWrite( f, header, offsetof( BspHeader, chunks ) + sizeof( BspLump ) * header->chunkCount );
	if ( useTempFile ) {
		for ( slot = 0; slot < header->chunkCount; ++slot ) {
			SafeWrite( tempFile, lumpPtrs[slot], header->chunks[slot].length );
			if ( padCount = -header->chunks[slot].length & 3 ) {
				SafeWrite( tempFile, &pad, padCount );
			}
		}
		fclose( tempFile );
		CopyFileA( tempName, filename, FALSE );
		DeleteFileA( tempName );
	} else {
		for ( slot = 0; slot < header->chunkCount; ++slot ) {
			SafeWrite( f, lumpPtrs[slot], header->chunks[slot].length );
			if ( padCount = -header->chunks[slot].length & 3 ) {
				SafeWrite( f, &pad, padCount );
			}
		}
		fclose( f );
	}
}

void PrintLumpUsage( const char *name, int count, int bytes, int capacity, float percentPerByte ) {
	char	countText[16];
	float	pct;
	float	size;

	countText[0] = 0;
	if ( count >= 0 ) {
		_itoa( count, countText, 10 );
	}
	if ( !capacity ) {
		pct = 0.0f;
	} else {
		pct = (float)bytes / capacity * 100.0;
	}
	if ( pct > 75.0 ) {
		printf( "^1", pct );
	}
	printf( "%6.2f%% ", pct );
	size = bytes;
	printf( "%6s %-18s %8i B %6.0f KB %5.1f%%\n", countText, name, bytes, size / 1024.0, size * percentPerByte );
}

void PrintBSPFileSizes(int fileSize)
{
	if (!num_entities)
		ParseEntities();
	const float percentPerByte = 100.0 / fileSize;
	printf("\n");
	printf(" Limit%%  Count Lump                   Bytes Kilobytes   BSP%%\n");
	printf("------------------------------------------------------------\n");
	PrintLumpUsage("models", diskBrushModelCount, diskBrushModelCount * sizeof(diskBrushModels[0]), sizeof(diskBrushModels), percentPerByte);
	PrintLumpUsage("materials", numShaders, numShaders * sizeof(dshaders[0]), sizeof(dshaders), percentPerByte);
	PrintLumpUsage("brushes", numbrushes, numbrushes * sizeof(dbrushes[0]), sizeof(dbrushes), percentPerByte);
	PrintLumpUsage("brushsides", numbrushsides, numbrushsides * sizeof(dbrushsides[0]), sizeof(dbrushsides), percentPerByte);
	PrintLumpUsage("brushverts", numbrushverts, numbrushverts * sizeof(dbrushverts[0]), sizeof(dbrushverts), percentPerByte);
	PrintLumpUsage("part_inds", numuinds, numuinds * sizeof(duinds[0]), sizeof(duinds), percentPerByte);
	PrintLumpUsage("planes", numplanes, numplanes * sizeof(dplanes[0]), sizeof(dplanes), percentPerByte);
	PrintLumpUsage("entdata", num_entities, entdatasize, sizeof(dEntstring), percentPerByte);
	printf("\n");
	PrintLumpUsage("nodes", numnodes, numnodes * sizeof(dnodes[0]), sizeof(dnodes), percentPerByte);
	PrintLumpUsage("leafs", numleafs, numleafs * sizeof(dleafs[0]), sizeof(dleafs), percentPerByte);
	PrintLumpUsage("leafbrushes", numleafbrushes, numleafbrushes * sizeof(dleafbrushes[0]), sizeof(dleafbrushes), percentPerByte);
	PrintLumpUsage("leafsurfaces", numleafsurfaces, sizeof(dleafsurfaces[0]) * numleafsurfaces, sizeof(dleafsurfaces), percentPerByte);
	PrintLumpUsage("collisionverts", collisionVertCount, sizeof(collisionVerts[0]) * collisionVertCount, sizeof(collisionVerts), percentPerByte);
	PrintLumpUsage("collisiontris", collisionTriCount, sizeof(collisionTris[0]) * collisionTriCount * 3, sizeof(collisionTris), percentPerByte);
	PrintLumpUsage("collisionedgewalk", 3 * collisionTriCount, BspAlignedPackedCount(collisionTriCount), BspAlignedPackedCount(MAX_MAP_COLLISIONTRIS), percentPerByte);
	PrintLumpUsage("collisionborders", collisionBorderCount, sizeof(collisionBorders[0]) * collisionBorderCount, sizeof(collisionBorders), percentPerByte);
	PrintLumpUsage("collisionparts", collisionPartCount, sizeof(collisionParts[0]) * collisionPartCount, sizeof(collisionParts), percentPerByte);
	PrintLumpUsage("collisionaabbs", collisionAabbCount, sizeof(collisionAabbs[0]) * collisionAabbCount, sizeof(collisionAabbs), percentPerByte);
	PrintLumpUsage("layered verts", diskVertCount[0], diskVertCount[0] * sizeof(diskGfxVertices[0][0]), MAX_MAP_LAYERED_DRAW_VERTS * sizeof(diskGfxVertices[0][0]), percentPerByte);
	PrintLumpUsage("layered data", diskVertCount[0], diskVertLayerDataUsed, sizeof(diskVertLayerData), percentPerByte);
	PrintLumpUsage("simple verts", diskVertCount[1], sizeof(diskGfxVertices[1][0]) * diskVertCount[1], sizeof(diskGfxVertices[1]), percentPerByte);
	PrintLumpUsage("layered indexes", drawIndexCount[0], drawIndexCount[0] * sizeof(drawIndexes[0][0]), MAX_MAP_LAYERED_DRAW_INDICES * sizeof(drawIndexes[0][0]), percentPerByte);
	PrintLumpUsage("simple indexes", drawIndexCount[1], sizeof(drawIndexes[1][0]) * drawIndexCount[1], sizeof(drawIndexes[1]), percentPerByte);
	PrintLumpUsage("layered tri soups", diskTriSoupCount[0], diskTriSoupCount[0] * sizeof(diskTriSoups[0][0]), sizeof(diskTriSoups[0]), percentPerByte);
	PrintLumpUsage("simple tri soups", diskTriSoupCount[1], sizeof(diskTriSoups[1][0]) * diskTriSoupCount[1], sizeof(diskTriSoups[1]), percentPerByte);
	PrintLumpUsage("lightmaps", numLightBytes / (512 * 1536 * 4), numLightBytes, sizeof(lightBytes), percentPerByte);
	PrintLumpUsage("light grid header", 1, BspIntervalEncodedLength(), 0, percentPerByte);
	PrintLumpUsage("light grid rows", BspIntervalItemCount(), lightGridRowDataUsed, sizeof(lightGridRowData), percentPerByte);
	PrintLumpUsage("light grid points", lightGridEntryCount, lightGridEntryCount * sizeof(lightGridEntries[0]), sizeof(lightGridEntries), percentPerByte);
	PrintLumpUsage("light grid colors", lightGridColorCount, lightGridColorCount * sizeof(lightGridColors[0]), sizeof(lightGridColors), percentPerByte);
	PrintLumpUsage("visibility", -1, numVisBytes, sizeof(visBytes), percentPerByte);
	PrintLumpUsage("portalverts", numPortalVerts, sizeof(dportalVerts[0]) * numPortalVerts, sizeof(dportalVerts), percentPerByte);
	PrintLumpUsage("layered aabbtrees", diskAabbTreeCount[0], sizeof(diskAabbTrees[0][0]) * diskAabbTreeCount[0], sizeof(diskAabbTrees[0]), percentPerByte);
	PrintLumpUsage("simple aabbtrees", diskAabbTreeCount[1], sizeof(diskAabbTrees[1][0]) * diskAabbTreeCount[1], sizeof(diskAabbTrees[1]), percentPerByte);
	PrintLumpUsage("cells", numCells, numCells * sizeof(dcells[0]), sizeof(dcells), percentPerByte);
	PrintLumpUsage("portals", numPortals, sizeof(dportals[0]) * numPortals, sizeof(dportals), percentPerByte);
	PrintLumpUsage("cullgroups", numCullGroups, sizeof(cullGroups[0][0]) * numCullGroups, sizeof(cullGroups[0]), percentPerByte);
	PrintLumpUsage("cullgroupindexes", numCullGroupIndexes, sizeof(cullGroupIndexes[0]) * numCullGroupIndexes, sizeof(cullGroupIndexes), percentPerByte);
	PrintLumpUsage("reflection_probes", numReflectionProbes, numReflectionProbes * sizeof(reflectionProbes[0]), sizeof(reflectionProbes), percentPerByte);
	PrintLumpUsage("primary lights", primaryLightCount, primaryLightCount * sizeof(primaryLights[0]), sizeof(primaryLights), percentPerByte);
	PrintLumpUsage("water cells", numWaterCells, numWaterCells * sizeof(waterCells[0]), INT_MAX, percentPerByte);
	PrintLumpUsage("burnable cells", numBurnableCells, numBurnableCells * sizeof(burnableCells[0][0]), sizeof(burnableCells), percentPerByte);
	PrintLumpUsage("burnable cell data", burnableCellDataCount, burnableCellDataCount * sizeof(burnableCellData[0]), INT_MAX, percentPerByte);
	PrintLumpUsage("simple lightmaps", numSimpleLightmapBytes / (512 * 512 * 3), numSimpleLightmapBytes, sizeof(simpleLightmapBytes), percentPerByte);
	PrintLumpUsage("lod chains", numLodChains, numLodChains * sizeof(diskLodChains[0]), 0, percentPerByte);
	PrintLumpUsage("lod infos", numLodInfos, numLodInfos * sizeof(diskLodInfos[0]), 0, percentPerByte);
	PrintLumpUsage("lod surfaces", numLodSurfaces, numLodSurfaces * sizeof(diskLodSurfaces[0]), 0, percentPerByte);
	PrintLumpUsage("light regions", lightRegionCount, lightRegionCount, sizeof(lightRegions), percentPerByte);
	PrintLumpUsage("light region hulls", lightRegionHullCount, lightRegionHullCount * sizeof(lightRegionHulls[0]), sizeof(lightRegionHulls), percentPerByte);
	PrintLumpUsage("light region axes", lightRegionAxisCount, sizeof(lightRegionAxes[0]) * lightRegionAxisCount, sizeof(lightRegionAxes), percentPerByte);
	PrintLumpUsage("2d light grid lights", numLightGrid2dLights, 32 * numLightGrid2dLights, sizeof(lightGrid2dLights), percentPerByte);
	PrintLumpUsage("2d light grid indices", numLightGrid2dIndices, 8 * numLightGrid2dIndices, sizeof(lightGrid2dIndices), percentPerByte);
	PrintLumpUsage("2d light grid points", numLightGrid2dPoints, 24 * numLightGrid2dPoints, sizeof(lightGrid2dPoints), percentPerByte);
	PrintLumpUsage("2d light grid cells", numLightGrid2dCells, 56 * numLightGrid2dCells, sizeof(lightGrid2dCells), percentPerByte);
	PrintLumpUsage("light coronas", numLightCoronas, numLightCoronas * sizeof(lightCoronas[0]), sizeof(lightCoronas), percentPerByte);
	printf("\n");
	PrintLumpUsage("paths", pathSize != 0, pathSize, sizeof(dpaths), percentPerByte);
}

void StripTrailing( char *e ) {
	char	*s;

	s = e + strlen(e)-1;
	while (s >= e && *s <= 32)
	{
		*s = 0;
		s--;
	}
}

epair_t *ParseEpair( const char *key, const char **data_p ) {
	epair_t *e;

	e = (epair_t *)malloc( sizeof(epair_t) );
	memset( e, 0, sizeof(epair_t) );
	if ( strlen(key) >= MAX_KEY-1 ) {
		Error( "ParseEpair: token '%s' too long", key );
	}
	if ( key[strlen(key) - 2] == '\\' ) {
		Error( "ParseEpair: key '%s' ends with a '\\'\n", key );
	}
	if ( strchr( key, '\n' ) || strchr( key, '\r' ) ) {
		Error( "ParseEpair: key '%s' contains a newline character\n", key );
	}
	if ( strchr( key, '"' ) ) {
		Error( "ParseEpair: key '%s' contains a \" character, will cause parsing errors\n", key );
	}
	e->key = _strdup( key );
	key = Com_ParseOnLine( data_p );
	if ( strlen(key) >= MAX_VALUE-1 ) {
		Error( "ParseEpair: token '%s' too long", key );
	}
	if ( key[strlen(key) - 2] == '\\' ) {
		Error( "ParseEpair: value '%s' ends with a '\\'\n", key );
	}
	if ( strchr( key, '\n' ) || strchr( key, '\r' ) ) {
		Error( "ParseEpair: value '%s' contains a newline character (use of '\\' at end of value?)\n", key );
	}
	if ( strchr( key, '"' ) ) {
		Error( "ParseEpair: value '%s' contains a \" character, will cause parsing errors\n", key );
	}
	e->value = _strdup( key );

	// strip trailing spaces that sometimes get accidentally
	// added in the editor
	StripTrailing( e->key );
	StripTrailing( e->value );
	return e;
}

void EPairList_Free( epair_t *list ) {
	epair_t *ep, *next;

	ep = list;
	while ( ep ) {
		next = ep->next;
		free( ep->key );
		free( ep->value );
		free( ep );
		ep = next;
	}
}

int ParseEntity( const char **data_p, entity_t *entityList, int *entityCountPtr ) {
	const char *token;
	epair_t *e;
	entity_t *mapent;
	int entityCount;

	token = Com_Parse( data_p );
	if ( !token[0] ) {
		return 0;
	}
	if ( strcmp( token, "{" ) ) {
		Error( "ParseEntity: { not found" );
	}
	entityCount = *entityCountPtr;
	if ( entityCount == MAX_MAP_ENTITIES ) {
		Error( "MAX_MAP_ENTITIES exceeded" );
	}
	mapent = &entityList[entityCount];
	entityCount++;
	*entityCountPtr = entityCount;
	for (;;) {
		token = Com_Parse( data_p );
		if ( !token[0] ) {
			Error( "ParseEntity: EOF without closing brace" );
		}
		if ( !strcmp( token, "}" ) ) {
			break;
		}
		e = ParseEpair( token, data_p );
		e->next = mapent->epairs;
		mapent->epairs = e;
	}
	return 1;
}

static void ParseEntities( const char *data, entity_t *entityList, int *entityCountPtr ) {
	*entityCountPtr = 0;
	Com_BeginParseSession( "LUMP_ENTITIES" );
	while ( ParseEntity( &data, entityList, entityCountPtr ) ) {
	}
	Com_EndParseSession();
}

void ParseEntities( void ) {
	ParseEntities( dEntstring, entities, &num_entities );
}

void UnparseEntities( void ) {
	char	*buf, *end;
	epair_t	*ep;
	entity_t *ent;
	char	line[2048];
	char	key[1024], value[1024];

	buf = dEntstring;
	end = buf;
	*end = 0;

	for (int i=0 ; i<num_entities ; i++) {
		ent = &entities[i];
		if ( !ent->epairs ) {
			continue;	// ent got removed
		}

		strcat (end,"{\n");
		end += 2;

		for ( ep = ent->epairs ; ep ; ep=ep->next ) {
			strcpy (key, ep->key);
			StripTrailing (key);
			strcpy (value, ep->value);
			StripTrailing (value);

			sprintf (line, "\"%s\" \"%s\"\n", key, value);
			strcat (end, line);
			end += strlen(line);
		}
		strcat (end,"}\n");
		end += 2;

		assert( end == buf + strlen( buf ) );
		if (end > buf + MAX_MAP_ENTSTRING) {
			Error ("Entity string buffer overflow.  This is caused by too many entities and/or too many key pairs.  Max may need to be increased.");
		}
	}
	entdatasize = end - buf + 1;
}

const entity_t *FindEntityByKeyValue( const entity_t *ents, int entCount, const char *key, const char *value ) {
	int i;
	const entity_t *ent;
	const epair_t *ep;

	assert( ents );
	assert( key );
	assert( value );
	for ( i = 0; i < entCount; ++i ) {
		ent = &ents[i];
		for ( ep = ent->epairs; ep; ep = ep->next ) {
			if ( strcmp( ep->key, key ) ) {
				continue;
			}
			if ( strcmp( ep->value, value ) ) {
				continue;
			}
			return ent;
		}
	}
	return NULL;
}

static const entity_t *FindOldStaticModelEntity( const entity_t *oldEnts, int oldCount, const entity_t *newEnt ) {
	int i;
	const char *origin, *model;

	assert( oldEnts );
	assert( newEnt );
	origin = ValueForKey( newEnt, "origin" );
	model = ValueForKey( newEnt, "model" );
	if ( !origin[0] ) {
		return NULL;
	}
	if ( !model[0] ) {
		return NULL;
	}
	for ( i = 0; i < oldCount; ++i ) {
		const entity_t *oldEnt = &oldEnts[i];
		const char *classname = ValueForKey( oldEnt, "classname" );
		if ( strcmp( classname, "misc_model" ) ) {
			continue;
		}
		const char *oldOrigin = ValueForKey( oldEnt, "origin" );
		if ( strcmp( oldOrigin, origin ) ) {
			continue;
		}
		const char *oldModel = ValueForKey( oldEnt, "model" );
		if ( strcmp( oldModel, model ) ) {
			continue;
		}
		return oldEnt;
	}
	return NULL;
}

static void MergeStaticModelLight( const entity_t *oldEnts, int oldCount, entity_t *newEnt ) {
	assert( oldEnts );
	assert( newEnt );
	const entity_t *oldEnt = FindOldStaticModelEntity( oldEnts, oldCount, newEnt );
	if ( oldEnt ) {
		const char *light = ValueForKey( oldEnt, "gndLt" );
		if ( light[0] ) {
			SetKeyValue( newEnt, "gndLt", light );
		}
	}
}

static void MergeBrushModelOrigin( const entity_t *oldEnts, int oldCount, entity_t *newEnt ) {
	const entity_t *oldEnt;
	const char *oldEntityModel;

	assert( oldEnts );
	assert( newEnt );
	oldEntityModel = ValueForKey( newEnt, "model" );
	assert( oldEntityModel[0] == '*' );
	oldEnt = FindEntityByKeyValue( oldEnts, oldCount, "model", oldEntityModel );
	if ( oldEnt ) {
		const char *origin = ValueForKey( oldEnt, "origin" );
		if ( origin[0] ) {
			SetKeyValue( newEnt, "origin", origin );
		}
	}
}

void UnparseEntitiesWithOrigins( void ) {
	entity_t oldEnts[MAX_MAP_ENTITIES];
	int oldCount, i;
	entity_t *ent;
	epair_t *ep;

	ParseEntities( dEntstring, oldEnts, &oldCount );
	for ( i = 0; i < num_entities; ++i ) {
		ent = &entities[i];
		for ( ep = ent->epairs; ep; ep = ep->next ) {
			if ( !strcmp( ep->key, "classname" ) && !strcmp( ep->value, "misc_model" ) ) {
				MergeStaticModelLight( oldEnts, oldCount, ent );
			}
			if ( !strcmp( ep->key, "model" ) && ep->value[0] == '*' ) {
				MergeBrushModelOrigin( oldEnts, oldCount, ent );
			}
		}
	}
	UnparseEntities();
}

void PrintEntity( const entity_t *ent ) {
	epair_t	*ep;

	printf ("------- entity %p -------\n", ent);
	for (ep=ent->epairs ; ep ; ep=ep->next) {
		printf( "%s = %s\n", ep->key, ep->value );
	}

}

void DeleteKey( entity_t *ent, const char *key ) {
	epair_t **list = &ent->epairs;
	epair_t *ep;

	while ( *list ) {
		ep = *list;
		if ( !_stricmp( ep->key, key ) ) {
			*list = ep->next;
			free( ep->key );
			free( ep->value );
			free( ep );
			break;
		}
		list = &ep->next;
	}
}

void SetKeyValue( entity_t *ent, const char *key, const char *value ) {
	ent->epairs = EPairList_SetKeyValue( ent->epairs, key, value );
}

const char *ValueForKey( const entity_t *ent, const char *key ) {
	return ValueForKey( ent->epairs, key );
}

epair_t *EPairList_SetKeyValue( epair_t *list, const char *key, const char *value ) {
	epair_t *ep;

	for ( ep = list; ep; ep = ep->next ) {
		if ( !_stricmp( ep->key, key ) ) {
			free( ep->value );
			ep->value = _strdup( value );
			return list;
		}
	}
	ep = (epair_t *)malloc( sizeof(*ep) );
	ep->next = list;
	ep->key = _strdup( key );
	ep->value = _strdup( value );
	return ep;
}

void EPairList_RemoveKey( epair_t **list, const char *key ) {
	epair_t *ep;

	while ( *list ) {
		ep = *list;
		if ( !_stricmp( ep->key, key ) ) {
			*list = ep->next;
			free( ep->key );
			free( ep->value );
			free( ep );
			break;
		}
		list = &ep->next;
	}
}

bool EPairList_HasKey( const epair_t *ep, const char *key ) {
	for ( ; ep; ep = ep->next ) {
		if ( !_stricmp( ep->key, key ) ) {
			return true;
		}
	}
	return false;
}

const char *ValueForKey( const epair_t *pair, const char *key ) {
	for ( ; pair; pair = pair->next ) {
		if ( !_stricmp( pair->key, key ) ) {
			return pair->value;
		}
	}
	return "";
}

void GetVectorForKey( const epair_t *ep, const char *key, vec3_t vec ) {
	const char *k;
	int count;

	k = ValueForKey( ep, key );
	Vec3Clear( vec );
	count = sscanf( k, "%f %f %f", &vec[0], &vec[1], &vec[2] );
	if ( count == 1 || count == 2 ) {
		printf( "WARNING: key '%s' with value '%s', when it should be a vector; treating as '%g %g %g'\n",
			key, k, vec[0], vec[1], vec[2] );
	}
}

int IntForKey( const epair_t *ep, const char *key ) {
	const char *k;

	k = ValueForKey( ep, key );
	return atoi( k );
}

vec_t	FloatForKey( const entity_t *ent, const char *key ) {
	const char	*k;

	k = ValueForKey( ent, key );
	return atof(k);
}

int IntForKey( const entity_t *ent, const char *key ) {
	const char *k;

	k = ValueForKey( ent, key );
	return atoi( k );
}

void GetVectorForKey( const entity_t *ent, const char *key, vec3_t vec ) {
	const char *k;
	int count;

	k = ValueForKey( ent, key );
	Vec3Clear( vec );
	count = sscanf( k, "%f %f %f", &vec[0], &vec[1], &vec[2] );
	if ( count == 1 || count == 2 ) {
		printf( "WARNING: entity %i: key '%s' with value '%s', when it should be a vector; treating as '%g %g %g'\n",
			ent - entities, key, k, vec[0], vec[1], vec[2] );
	}
}

void ConvertBSPFile( const char *srcName, const char *dstName ) {
	LoadBSPFile( srcName, 0 );
	WriteBSPFile( dstName, false );
}

void SetFileExtensionRoot( const char *root ) {
	assert( strlen( root ) + strlen( BSP_EXTENSION_SUFFIX ) < ARRAY_COUNT( bspFileExtension ) );
	assert( strlen( root ) + strlen( PORTAL_EXTENSION_SUFFIX ) < ARRAY_COUNT( prtFileExtension ) );
	assert( strlen( root ) + strlen( POLYFILE_EXTENSION_SUFFIX ) < ARRAY_COUNT( polyFileExtension ) );

	sprintf( bspFileExtension, ".%s" BSP_EXTENSION_SUFFIX, root );
	sprintf( prtFileExtension, ".%s" PORTAL_EXTENSION_SUFFIX, root );
	sprintf( polyFileExtension, ".%s" POLYFILE_EXTENSION_SUFFIX, root );
}

const char *GetBspExtension( void ) {
	assert( bspFileExtension[0] );
	return bspFileExtension;
}

const char *GetPrtExtension( void ) {
	assert( prtFileExtension[0] );
	return prtFileExtension;
}

const char *GetPolyExtension( void ) {
	assert( polyFileExtension[0] );
	return polyFileExtension;
}
