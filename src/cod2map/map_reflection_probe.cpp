/* Reflection probes and their assignment to cells and draw surfaces. */
#include "qbsp.h"
#include "../src/universal/assertive.h"
#include <float.h>

node_t *NodeForPoint( node_t *node, vec3_t origin );
node_t *NodeForPointOpen( node_t *node, const vec3_t origin );

static DiskReflectionProbe *oldReflectionProbes = NULL;
int reflectionDebug = 0;
static unsigned int oldReflectionProbeCount = 0;
static bool reflectionIgnorePortals = false;
static char reflectionColorCorrection[MAX_QPATH] = { 0 };
static int reflectionCellVotes[MAX_MAP_CELLS] = { 0 };

enum {
	REFLECTION_PROBE_NONE = 0,
	MATERIAL_GAMEFLAG_REFLECTION = 0x10,
	REFLECTION_PIXEL_RED_SHIFT = 24,
	REFLECTION_PIXEL_GREEN_SHIFT = 16,
	REFLECTION_PIXEL_BLUE_SHIFT = 8,
	REFLECTION_PIXEL_ALPHA = 255
};

static byte RandomReflectionColorByte( void );

static float ProbeVertexDistanceSq( const DiskReflectionProbe *probe, const drawVert_t *vert )
{
	return Vec3DistanceSq( vert->xyz, probe->origin );
}

static float ProbeAverageDistanceSq( const DiskReflectionProbe *probe, const drawVert_t *verts, int vertCount )
{
	int i;
	float distance;
	assert( vertCount > 0 );
	distance = 0;
	for ( i = 0; i < vertCount; i++ ) distance += ProbeVertexDistanceSq( probe, &verts[i] );
	distance /= vertCount;
	return distance;
}

static void ReflectionSurfaceCentroid( const drawVert_t *verts, int vertCount, vec3_t center )
{
	int i;
	assert( vertCount > 0 );
	Vec3Clear( center );
	for ( i = 0; i < vertCount; i++ ) Vec3Add( center, verts[i].xyz, center );
	Vec3Scale( center, 1.0f / vertCount, center );
}

static int ReflectionSurfaceCenterCell( tree_t *tree, const drawVert_t *verts, int vertCount )
{
	vec3_t center;
	node_t *node;
	ReflectionSurfaceCentroid( verts, vertCount, center );
	assert( vertCount > 0 );
	Vec3Add( center, verts[0].normal, center );
	node = NodeForPointOpen( tree->headnode, center );
	assert( node );
	if ( node->cellnum == -1 ) {
		assert( numCells > 0 );
		return 0;
	} else {
		return node->cellnum;
	}
}

static int ReflectionSurfaceMajorityCell( tree_t *tree, const drawVert_t *verts, int vertCount )
{
	int bestCell;
	int i;
	int cellIndex;
	node_t *node;
	memset( reflectionCellVotes, 0, sizeof( reflectionCellVotes ) );
	for ( i = 0; i < vertCount; i++ ) {
		node = NodeForPointOpen( tree->headnode, verts[i].xyz );
		assert( node );
		if ( node->cellnum == -1 ) continue;
		bcassert( node->cellnum, MAX_MAP_CELLS );
		reflectionCellVotes[node->cellnum]++;
	}
	assert( numCells > 0 );
	bestCell = 0;
	for ( cellIndex = 1; cellIndex < numCells; cellIndex++ ) {
		if ( reflectionCellVotes[bestCell] < reflectionCellVotes[cellIndex] ) bestCell = cellIndex;
	}
	return bestCell;
}

static int ClosestReflectionProbe( const drawVert_t *verts, int vertCount )
{
	int i;
	float nearestLen;
	int bestProbe;
	float dist;
	bestProbe = REFLECTION_PROBE_NONE;
	nearestLen = FLT_MAX;
	for ( i = 0; i < numReflectionProbes; i++ ) {
		dist = ProbeAverageDistanceSq( &reflectionProbes[i], verts, vertCount );
		if ( dist < nearestLen ) {
			nearestLen = dist;
			bestProbe = i + 1;
		}
	}
	assert( bestProbe != REFLECTION_PROBE_NONE );
	return bestProbe;
}

static int ReflectionProbeForVertices( tree_t *tree, const drawVert_t *verts, int vertCount, bool useCenter )
{
	int cellIndex;
	unsigned int i;
	int probeIndex;
	int bestProbe;
	float bestDist;
	float dist;
	DiskGfxCell *cell;
	assert( numReflectionProbes >= 0 );
	if ( numReflectionProbes == 0 || vertCount == 0 ) return REFLECTION_PROBE_NONE;
	if ( reflectionIgnorePortals ) return ClosestReflectionProbe( verts, vertCount );
	if ( useCenter ) cellIndex = ReflectionSurfaceCenterCell( tree, verts, vertCount );
	else cellIndex = ReflectionSurfaceMajorityCell( tree, verts, vertCount );
	cell = &dcells[cellIndex];
	assert( cell->reflectionProbeCount > 0 );
	bestProbe = REFLECTION_PROBE_INVALID;
	bestDist = FLT_MAX;
	assert( cell->reflectionProbeCount > 0 );
	for ( i = 0; i < cell->reflectionProbeCount; i++ ) {
		probeIndex = cell->reflectionProbes[i];
		dist = ProbeAverageDistanceSq( &reflectionProbes[probeIndex - 1], verts, vertCount );
		if ( dist < bestDist ) {
			bestDist = dist;
			bestProbe = probeIndex;
		}
	}
	assert( bestProbe != REFLECTION_PROBE_INVALID );
	return bestProbe;
}

static bool MaterialUsesReflectionProbe( const MaterialRaw *material )
{
	if ( material->info.gameFlags & MATERIAL_GAMEFLAG_REFLECTION ) return true;
	else return false;
}

static void AddCellReflectionProbe( int probeIndex, int cellIndex )
{
	DiskGfxCell *cell;
	bcassert( cellIndex, MAX_MAP_CELLS );
	cell = &dcells[cellIndex];
	if ( cell->reflectionProbeCount == sizeof( cell->reflectionProbes ) ) {
		Error( "ERROR: Cell %d has too many reflection probes %d.  Not adding probe at (%f %f %f) to cell.\n", cellIndex, sizeof( cell->reflectionProbes ), reflectionProbes[probeIndex].origin[0], reflectionProbes[probeIndex].origin[1], reflectionProbes[probeIndex].origin[2] );
		return;
	}
	assert( static_cast<byte>( probeIndex + 1 ) == probeIndex + 1 );
	cell->reflectionProbes[cell->reflectionProbeCount] = probeIndex + 1;
	cell->reflectionProbeCount++;
}

static void ClearCellReflectionProbes( void )
{
	int i;
	for ( i = 0; i < numCells; i++ ) dcells[i].reflectionProbeCount = 0;
}

static void CopyCellReflectionProbes( int to, int from )
{
	assert( to != from );
	bcassert( to, numCells );
	bcassert( from, numCells );
	assert( dcells[to].reflectionProbeCount == 0 );
	assert( dcells[from].reflectionProbeCount > 0 );
	dcells[to].reflectionProbeCount = dcells[from].reflectionProbeCount;
	memcpy( dcells[to].reflectionProbes, dcells[from].reflectionProbes, dcells[from].reflectionProbeCount );
}

static float ReflectionTriangleArea( const vec3_t a, const vec3_t b, const vec3_t c )
{
	vec3_t edgeAB, ac, cross;
	Vec3Sub( b, a, edgeAB );
	Vec3Sub( c, a, ac );
	Vec3Cross( edgeAB, ac, cross );
	return Vec3Length( cross ) * 0.5;
}

static float ReflectionPortalArea( const winding_t *winding )
{
	float localTotal;
	int count;
	assert( winding->ptCount >= 3 );
	count = winding->ptCount;
	localTotal = 0;
	while ( count >= 3 ) {
		localTotal += ReflectionTriangleArea( winding->pts[0], winding->pts[count - 2], winding->pts[count - 1] );
		count--;
	}
	return localTotal;
}

static void ReflectionNeighborAreas_r( int cellIndex, float *areas, node_t *node )
{
	portal_t *portal;
	node_t *other_node;
	int side;
	if ( node->planenum != PLANENUM_LEAF ) {
		ReflectionNeighborAreas_r( cellIndex, areas, node->children[0] );
		ReflectionNeighborAreas_r( cellIndex, areas, node->children[1] );
		return;
	}
	if ( node->opaque == 1 ) return;
	if ( node->cellnum != cellIndex ) return;
	for ( portal = node->portals; portal; portal = portal->next[side] ) {
		side = portal->nodes[1] == node;
		if ( !Portal_Passable( portal ) ) continue;
		other_node = portal->nodes[!side];
		bcassert( other_node->cellnum, numCells );
		if ( other_node->cellnum == cellIndex ) continue;
		bcassert( other_node->cellnum, numCells );
		if ( !dcells[other_node->cellnum].reflectionProbeCount ) continue;
		areas[other_node->cellnum] += ReflectionPortalArea( portal->winding );
	}
}

static int BestReflectionNeighbor( int cellIndex, node_t *headnode )
{
	float areaTable[MAX_MAP_CELLS];
	int bestCellIndex;
	float bestArea;
	int j;
	memset( areaTable, 0, sizeof( areaTable ) );
	ReflectionNeighborAreas_r( cellIndex, areaTable, headnode );
	assert( numCells < MAX_MAP_CELLS );
	bestCellIndex = -1;
	bestArea = 0;
	for ( j = 0; j < numCells; j++ ) {
		if ( areaTable[j] > bestArea ) {
			bestArea = areaTable[j];
			bestCellIndex = j;
			assert( bestCellIndex != cellIndex );
		}
	}
	return bestCellIndex;
}

static void FillEmptyCellReflectionProbes( node_t *headnode )
{
	int emptyCount;
	int numCopied;
	int i;
	int neighborCell;
	do {
		emptyCount = 0;
		numCopied = 0;
		for ( i = 0; i < numCells; i++ ) {
			if ( !dcells[i].reflectionProbeCount ) {
				emptyCount++;
				neighborCell = BestReflectionNeighbor( i, headnode );
				if ( neighborCell != -1 ) {
					CopyCellReflectionProbes( i, neighborCell );
					numCopied++;
				}
			}
		}
	} while ( emptyCount && numCopied );
	if ( emptyCount ) {
		for ( i = 0; i < numCells; i++ ) {
			if ( !dcells[i].reflectionProbeCount ) {
				dcells[i].reflectionProbeCount = 1;
				dcells[i].reflectionProbes[0] = REFLECTION_PROBE_NONE;
			}
		}
	}
}

void AssignCellReflectionProbes( tree_t *tree )
{
	int i;
	node_t *node;
	ClearCellReflectionProbes();
	assert( tree );
	assert( tree->headnode );
	for ( i = 0; i < numReflectionProbes; i++ ) {
		node = NodeForPoint( tree->headnode, reflectionProbes[i].origin );
		if ( node->opaque == 1 ) {
			Error( "ERROR: Reflection probe at (%.1f %.1f %.1f) is in solid.\n", reflectionProbes[i].origin[0], reflectionProbes[i].origin[1], reflectionProbes[i].origin[2] );
			return;
		}
		assert( node );
		AddCellReflectionProbe( i, node->cellnum );
	}
	if ( !numReflectionProbes ) return;
	FillEmptyCellReflectionProbes( tree->headnode );
}

void AssignSurfaceReflectionProbes( tree_t *tree, int firstSurface )
{
	mapDrawSurface_t *ds;
	for ( int i = firstSurface; i < numMapDrawSurfs; i++ ) {
		ds = &mapDrawSurfs[i];
		if ( !MaterialUsesReflectionProbe( ds->mtlTex ) ) {
			ds->reflectionProbeIndex = REFLECTION_PROBE_NONE;
			continue;
		}
		ds->reflectionProbeIndex = ReflectionProbeForVertices( tree, ds->verts, ds->vertCount, !ds->triangleSoup && !ds->patch );
	}
}

static byte RandomReflectionColorByte( void )
{
	return (byte)( rand() / (double)RAND_MAX * 255.0 );
}

static void DebugReflectionProbePixels( DiskReflectionProbe *probe )
{
	byte r, g, b;
	unsigned int clr;
	const int pixels = sizeof( probe->pixels ) / sizeof( clr );
	int j;
	r = RandomReflectionColorByte();
	g = RandomReflectionColorByte();
	b = RandomReflectionColorByte();
	clr = (r << REFLECTION_PIXEL_RED_SHIFT) | (g << REFLECTION_PIXEL_GREEN_SHIFT) | (b << REFLECTION_PIXEL_BLUE_SHIFT) | REFLECTION_PIXEL_ALPHA;
	for ( j = 0; j < pixels; j++ ) memcpy( &probe->pixels[j * sizeof( clr )], &clr, sizeof( clr ) );
}

static void FillReflectionProbePixels( DiskReflectionProbe *probe, byte value )
{
	memset( probe->pixels, value, sizeof( probe->pixels ) );
}

static void CopyReflectionProbePixels( DiskReflectionProbe *probe, const DiskReflectionProbe *from )
{
	memcpy( probe->pixels, from->pixels, sizeof( probe->pixels ) );
}

void SaveOriginalReflectionProbes( void )
{
	int bytes;
	oldReflectionProbeCount = numReflectionProbes;
	bytes = numReflectionProbes * sizeof( reflectionProbes[0] );
	oldReflectionProbes = (DiskReflectionProbe *)malloc( bytes );
	memcpy( oldReflectionProbes, reflectionProbes, bytes );
	numReflectionProbes = 0;
}

void FreeOriginalReflectionProbes( void )
{
	free( oldReflectionProbes );
	oldReflectionProbes = NULL;
	oldReflectionProbeCount = 0;
}

static DiskReflectionProbe *FindOriginalReflectionProbe( const DiskReflectionProbe *probe )
{
	int i;
	for ( i = 0; i < oldReflectionProbeCount; i++ ) {
		if ( Vec3Compare( probe->origin, oldReflectionProbes[i].origin ) ) return &oldReflectionProbes[i];
	}
	return NULL;
}

void ReadReflectionColorCorrection( entity_t *ent )
{
	const char *cc_name;
	int i;
	cc_name = ValueForKey( ent, "reflection_color_correction" );
	assert( cc_name );
	if ( I_strlen( cc_name ) >= MAX_QPATH ) Error( "ERROR: color_correction name '%s' exceed %d characters.\n", cc_name, MAX_QPATH );
	if ( cc_name[0] ) I_strncpyz( reflectionColorCorrection, cc_name, MAX_QPATH );
	for ( i = 0; i < numReflectionProbes; i++ ) {
		if ( !reflectionProbes[i].name[0] ) I_strncpyz( reflectionProbes[i].name, reflectionColorCorrection, MAX_QPATH );
	}
}

void ReadReflectionIgnorePortals( entity_t *ent )
{
	const char *name;
	name = ValueForKey( ent, "reflection_ignore_portals" );
	assert( name );
	if ( name[0] && name[0] != '0' ) reflectionIgnorePortals = true;
}

void AddReflectionProbe( entity_t *ent )
{
	DiskReflectionProbe *probe;
	const char *cc_name;
	DiskReflectionProbe *prior;
	if ( numReflectionProbes == MAX_MAP_REFLECTION_PROBES ) Error( "ERROR: More than %i reflection probes\n", MAX_MAP_REFLECTION_PROBES );
	probe = &reflectionProbes[numReflectionProbes];
	numReflectionProbes++;
	GetVectorForKey( ent, "origin", probe->origin );
	cc_name = ValueForKey( ent, "color_correction" );
	assert( cc_name );
	if ( I_strlen( cc_name ) >= MAX_QPATH ) Error( "ERROR: color_correction name '%s' exceed %d characters.\n", cc_name, MAX_QPATH );
	if ( !cc_name[0] ) I_strncpyz( probe->name, reflectionColorCorrection, MAX_QPATH );
	else I_strncpyz( probe->name, cc_name, MAX_QPATH );
	prior = FindOriginalReflectionProbe( probe );
	if ( reflectionDebug ) DebugReflectionProbePixels( probe );
	else if ( prior ) CopyReflectionProbePixels( probe, prior );
	else FillReflectionProbePixels( probe, 0 );
}
