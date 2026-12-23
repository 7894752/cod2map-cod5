/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "qbsp.h"
#include "tris.h"
#include "materials.h"
#include "../src/universal/com_color.h"
#include <exception>
#include <float.h>
#include <limits.h>

// Group triangle surfaces in lightmap space and pack their projected bounds.

#define MAX_LIGHTMAP_MATERIALS 2448
#define LMAP_POINT_LIMIT 1024
#define LMAP_PLANE_EPSILON 0.1f
#define LMAP_RECLAIM_SIZE 8
#define LMAP_WIDTH_MIN 512
#define LMAP_HEIGHT_MIN 512
#define LMAP_COORD_EPSILON (0.05f / LMAP_WIDTH_MIN)
#define LMAP_BOUNDS_EPSILON 0.00007324219f

struct LightmapGroup;

struct triSurfLmap_t
{
	vec2_t bounds[2];
	vec4_t vecs[2];
	LightmapGroup *group;
	triSurf_t *prevInGroup;
	triSurf_t *nextInGroup;
	triSurf_t *nextInMaterial;
};

struct LightmapGroup
{
	vec2_t bounds[2];
	unsigned int id;
	unsigned int *groupBits;
	triSurf_t *firstSurf;
	LightmapGroup *prev;
	LightmapGroup *next;
};

struct LightmapProjectedPoint
{
	vec2_t coords;
	vec3_t xyz;
};

struct LightmapSpan
{
	short w;
	short h;
};

struct TrisLmapGlobals
{
	triSurf_t *surf;
	LightmapGroup *groups;
	unsigned int groupCount;
	int sortedMtlCount;
	triSurf_t *sortedMtl[MAX_LIGHTMAP_MATERIALS];
	int surfCountLmap;
	int surfCountNoLmap;
	triSurf_t **surfArray;
	int reclaimX;
	int reclaimY;
	const vec4_t *reclaimVecs;
	LightmapSpan *span;
};

static TrisLmapGlobals trisLmapGlob;

extern float smoothAngle;
extern bool debugLightmaps;

int GetTrisTransientMode();
int GetTriSurfCount();
void AddAllowedLightmap( int lightmapNum );
int FreeAllowedLightmaps();
void ValidateTriLmapCoords( const winding_t *w, const triSurfProps_t *props );
bool MapHasErrors();
void ForEachTriSurf( void (*callback)( triSurf_t *surf, bool selected ), triSurf_t *selectedSurf );
triSurfProps_t *CopyTriSurfProps( const triSurfProps_t *props );
vec_t WindingAreaWithKnownNormal( const winding_t *w, const vec3_t normal );
int LightmapPixelExtent( float minCoord, float maxCoord );
qboolean AllocLightmapRectangle( int w, int h, int *lightmapNum, int *x, int *y, qboolean *rotated );
void PrintWindingMapError( int type, winding_t *w, int mapIndex, int entitynum, int brushnum, const char *fmt, ... );
int LightmapMinPixel( float coord );
int LightmapMaxPixel( float coord );
void AddLightmapBlock( int lightmapNum, int x, int y, int width, int height );
void PreprocessTriSurfForTesselation( triSurf_t *surf );

static bool lightmapAllocFailed;

static void ExpandLightmapBounds( float epsilon, vec2_t bounds[2] )
{
	bounds[0][0] -= epsilon;
	bounds[0][1] -= epsilon;
	bounds[1][0] += epsilon;
	bounds[1][1] += epsilon;
}

void ValidateTriSurfLightmap( const triSurf_t *surf )
{
	unsigned int pointIndex;
	vec2_t lmapCoords;
	assert( GetTrisTransientMode() == TRIS_TRANSIENT_LMAP );
	assert( surf->transient.lmap );
	assert( surf->transient.lmap->group );
	assert( surf->props );
	assert( !Vec4Compare( surf->transient.lmap->vecs[0], vec4_origin ) );
	assert( !Vec4Compare( surf->transient.lmap->vecs[1], vec4_origin ) );
	for ( pointIndex = 0; pointIndex < surf->w->ptCount; pointIndex++ )
	{
		lmapCoords[0] = Vec3Dot( surf->w->pts[pointIndex], surf->transient.lmap->vecs[0] ) + surf->transient.lmap->vecs[0][3];
		lmapCoords[1] = Vec3Dot( surf->w->pts[pointIndex], surf->transient.lmap->vecs[1] ) + surf->transient.lmap->vecs[1][3];
		assert( PointInBounds2D( lmapCoords, surf->transient.lmap->bounds[0], surf->transient.lmap->bounds[1] ) );
		assert( PointInBounds2D( lmapCoords, surf->transient.lmap->group->bounds[0], surf->transient.lmap->group->bounds[1] ) );
	}
}

void ValidateLightmapGroup( const LightmapGroup *group )
{
	triSurf_t *surf;
	triSurf_t *surfPrev;
#ifndef NDEBUG
	assert( group );
	surfPrev = NULL;
	for ( surf = group->firstSurf; surf; surf = surf->transient.lmap->nextInGroup )
	{
		assert( surf->transient.lmap );
		assert( surf->transient.lmap->group == group );
		assert( surf->transient.lmap->prevInGroup == surfPrev );
		surfPrev = surf;
	}
#endif
}

static void AllocLightmapGroupForSurf( triSurf_t *surf )
{
	LightmapGroup *group;
	unsigned int pointIndex;
	vec2_t lmapCoords;
	assert( surf );
	assert( surf->props );
	assert( !Vec4Compare( surf->props->lmapVecs[0], vec4_origin ) );
	assert( !Vec4Compare( surf->props->lmapVecs[1], vec4_origin ) );
	assert( GetTrisTransientMode() == TRIS_TRANSIENT_LMAP );
	group = new LightmapGroup;
	surf->transient.lmap = new triSurfLmap_t;
	if ( !group || !surf->transient.lmap ) Error( "Out of memory: couldn't allocate %i bytes for a new lightmap group\n", sizeof( *group ) + sizeof( *surf->transient.lmap ) );
	group->next = trisLmapGlob.groups;
	if ( group->next ) group->next->prev = group;
	group->prev = NULL;
	trisLmapGlob.groups = group;
	group->id = trisLmapGlob.groupCount++;
	group->groupBits = NULL;
	group->firstSurf = surf;
	ClearBounds2D( group->bounds[0], group->bounds[1] );
	for ( pointIndex = 0; pointIndex < surf->w->ptCount; pointIndex++ )
	{
		lmapCoords[0] = Vec3Dot( surf->w->pts[pointIndex], surf->props->lmapVecs[0] ) + surf->props->lmapVecs[0][3];
		lmapCoords[1] = Vec3Dot( surf->w->pts[pointIndex], surf->props->lmapVecs[1] ) + surf->props->lmapVecs[1][3];
		AddPointToBounds2D( lmapCoords, group->bounds[0], group->bounds[1] );
	}
	ExpandLightmapBounds( LMAP_BOUNDS_EPSILON, group->bounds );
	surf->transient.lmap->group = group;
	surf->transient.lmap->prevInGroup = NULL;
	surf->transient.lmap->nextInGroup = NULL;
	Vec2Copy( group->bounds[0], surf->transient.lmap->bounds[0] );
	Vec2Copy( group->bounds[1], surf->transient.lmap->bounds[1] );
	Vec4Copy( surf->props->lmapVecs[0], surf->transient.lmap->vecs[0] );
	Vec4Copy( surf->props->lmapVecs[1], surf->transient.lmap->vecs[1] );
	ValidateTriSurfLightmap( surf );
}

// Reconstruction (not original source).
static void CopyLightmapWindingPoints( const winding_t *w, vec3_t *points )
{
	unsigned int pointIndex;
	assert( w );
	for ( pointIndex = 0; pointIndex < w->ptCount; pointIndex++ ) Vec3Copy( w->pts[pointIndex], points[pointIndex] );
}

static void FreeLightmapGroup( LightmapGroup *group )
{
	if ( group->next ) group->next->prev = group->prev;
	if ( group->prev ) group->prev->next = group->next;
	else trisLmapGlob.groups = group->next;
	if ( group->groupBits ) delete[] group->groupBits;
	if ( group->id == trisLmapGlob.groupCount - 1 ) trisLmapGlob.groupCount--;
	delete group;
}

static void FreeAllLightmapGroups()
{
	triSurf_t *surf;
	triSurf_t *next;
	while ( trisLmapGlob.groups )
	{
		for ( surf = trisLmapGlob.groups->firstSurf; surf; surf = next )
		{
			next = surf->transient.lmap->nextInGroup;
			delete surf->transient.lmap;
			surf->transient.lmap = NULL;
		}
		FreeLightmapGroup( trisLmapGlob.groups );
	}
	trisLmapGlob.groupCount = 0;
}

static bool ValidateLightmapShift( const vec3_t point, const vec4_t vecs0[2], const vec4_t vecs1[2], bool haveShift, vec2_t shift )
{
	vec2_t coords[2];
	vec2_t difference;
	coords[0][0] = Vec3Dot( point, vecs0[0] ) + vecs0[0][3];
	coords[0][1] = Vec3Dot( point, vecs0[1] ) + vecs0[1][3];
	coords[1][0] = Vec3Dot( point, vecs1[0] ) + vecs1[0][3];
	coords[1][1] = Vec3Dot( point, vecs1[1] ) + vecs1[1][3];
	Vec2Sub( coords[1], coords[0], difference );
	if ( !haveShift )
	{
		shift[0] = floor( difference[0] * LIGHTMAP_SIZE + 0.5f ) * (1.0 / LIGHTMAP_SIZE);
		shift[1] = floor( difference[1] * LIGHTMAP_SIZE + 0.5f ) * (1.0 / LIGHTMAP_SIZE);
	}
	if ( !Vec2CompareCustomEpsilon( difference, shift, LMAP_COORD_EPSILON ) ) return false;
	return true;
}

static bool LightmapWindingHasVertex( const winding_t *w, const vec3_t point, float epsilon )
{
	unsigned int pointIndex;
	for ( pointIndex = 0; pointIndex < w->ptCount; pointIndex++ )
	{
		if ( Vec3CompareCustomEpsilon( w->pts[pointIndex], point, epsilon ) ) return true;
	}
	return false;
}

static bool FindLightmapSharedShift( const triSurf_t *surf0, const triSurf_t *surf1, bool *haveShift, vec2_t shift )
{
	const winding_t *w;
	unsigned int pointIndex;
	w = surf0->w;
	for ( pointIndex = 0; pointIndex < w->ptCount; pointIndex++ )
	{
		if ( !PointInBounds( w->pts[pointIndex], surf1->mins, surf1->maxs ) ) continue;
		if ( !LightmapWindingHasVertex( surf1->w, w->pts[pointIndex], 0.01f ) ) continue;
		if ( !ValidateLightmapShift( w->pts[pointIndex], surf0->transient.lmap->vecs, surf1->transient.lmap->vecs, *haveShift, shift ) ) return false;
		*haveShift = true;
	}
	return true;
}

static bool LightmapGroupHasPairFlag( const LightmapGroup *group, unsigned int id )
{
	unsigned int mask;
	unsigned int word;
	if ( group->groupBits )
	{
		mask = 1u << (id & 31);
		word = id >> 5;
		if ( group->groupBits[word] & mask ) return true;
	}
	return false;
}

static bool LightmapGroupsHavePairFlag( const LightmapGroup *group0, const LightmapGroup *group1 )
{
	if ( group0->id < group1->id ) return LightmapGroupHasPairFlag( group1, group0->id );
	else return LightmapGroupHasPairFlag( group0, group1->id );
}

static void MarkLightmapGroupPairBit( LightmapGroup *group, unsigned int id )
{
	unsigned int wordCount;
	unsigned int mask;
	unsigned int word;
	if ( !group->groupBits )
	{
		wordCount = (group->id + 31) >> 5;
		group->groupBits = new unsigned int[wordCount];
		memset( group->groupBits, 0, wordCount * sizeof( group->groupBits[0] ) );
	}
	mask = 1u << (id & 31);
	word = id >> 5;
	group->groupBits[word] |= mask;
}

static void MarkLightmapGroupPair( LightmapGroup *group0, LightmapGroup *group1 )
{
	if ( group0->id < group1->id ) MarkLightmapGroupPairBit( group1, group0->id );
	else MarkLightmapGroupPairBit( group0, group1->id );
}

static void MergeLightmapGroups( LightmapGroup *groupGrow, LightmapGroup *groupKill, const vec2_t lmapShift )
{
	vec2_t shiftedBounds[2];
	vec2_t bounds[2];
	vec2_t size;
	int coordIndex;
	int span;
	int otherSize;
	int baseSize;
	triSurf_t *surf;
	triSurf_t *lastSurf;
	assert( GetTrisTransientMode() == TRIS_TRANSIENT_LMAP );
	assert( groupGrow );
	assert( groupKill );
	assert( groupGrow != groupKill );
	assert( lmapShift );
	Vec2Add( groupKill->bounds[0], lmapShift, shiftedBounds[0] );
	Vec2Add( groupKill->bounds[1], lmapShift, shiftedBounds[1] );
	Vec2Copy( groupGrow->bounds[0], bounds[0] );
	Vec2Copy( groupGrow->bounds[1], bounds[1] );
	ExpandBounds2D( shiftedBounds[0], shiftedBounds[1], bounds[0], bounds[1] );
	Vec2Sub( bounds[1], bounds[0], size );
	for ( coordIndex = 0; coordIndex < 2; coordIndex++ )
	{
		span = LightmapPixelExtent( bounds[0][coordIndex], bounds[1][coordIndex] );
		if ( span >= LIGHTMAP_SIZE ) return;
		otherSize = LightmapPixelExtent( groupKill->bounds[0][coordIndex], groupKill->bounds[1][coordIndex] );
		baseSize = LightmapPixelExtent( groupGrow->bounds[0][coordIndex], groupGrow->bounds[1][coordIndex] );
		if ( span > otherSize + baseSize + 1 ) return;
	}
	Vec2Copy( shiftedBounds[0], groupKill->bounds[0] );
	Vec2Copy( shiftedBounds[1], groupKill->bounds[1] );
	for ( surf = groupKill->firstSurf; surf; surf = surf->transient.lmap->nextInGroup )
	{
		surf->transient.lmap->vecs[0][3] += lmapShift[0];
		surf->transient.lmap->vecs[1][3] += lmapShift[1];
		Vec2Add( surf->transient.lmap->bounds[0], lmapShift, surf->transient.lmap->bounds[0] );
		Vec2Add( surf->transient.lmap->bounds[1], lmapShift, surf->transient.lmap->bounds[1] );
		ValidateTriSurfLightmap( surf );
	}
	lastSurf = NULL;
	for ( surf = groupKill->firstSurf; surf; surf = surf->transient.lmap->nextInGroup )
	{
		surf->transient.lmap->group = groupGrow;
		lastSurf = surf;
	}
	sanityCheck( lastSurf );
	sanityCheck( lastSurf->transient.lmap->nextInGroup == NULL );
	Vec2Copy( bounds[0], groupGrow->bounds[0] );
	Vec2Copy( bounds[1], groupGrow->bounds[1] );
	assert( groupGrow->firstSurf );
	assert( groupGrow->firstSurf->transient.lmap );
	assert( groupGrow->firstSurf->transient.lmap->prevInGroup == NULL );
	lastSurf->transient.lmap->nextInGroup = groupGrow->firstSurf;
	lastSurf->transient.lmap->nextInGroup->transient.lmap->prevInGroup = lastSurf;
	groupGrow->firstSurf = groupKill->firstSurf;
	FreeLightmapGroup( groupKill );
	ValidateLightmapGroup( groupGrow );
}

static void WindingPlaneDistances( const winding_t *w, const vec4_t plane, float *distances, float *minDist, float *maxDist )
{
	unsigned int pointIndex;
	*minDist = FLT_MAX;
	*maxDist = -FLT_MAX;
	for ( pointIndex = 0; pointIndex < w->ptCount; pointIndex++ )
	{
		distances[pointIndex] = Vec3Dot( w->pts[pointIndex], plane ) - plane[3];
		if ( *minDist > distances[pointIndex] ) *minDist = distances[pointIndex];
		if ( *maxDist < distances[pointIndex] ) *maxDist = distances[pointIndex];
	}
}

static unsigned int CollectLightmapPlanePoints( const winding_t *w, const float *distances, vec3_t *points, unsigned int ptLimit )
{
	int sides[LMAP_POINT_LIMIT + 1];
	unsigned int pointIndex;
	unsigned int next;
	unsigned int ptCount;
	unsigned int axis;
	const float *p0;
	const float *p1;
	for ( pointIndex = 0; pointIndex < w->ptCount; pointIndex++ )
	{
		if ( distances[pointIndex] < -LMAP_PLANE_EPSILON ) sides[pointIndex] = SIDE_BACK;
		else if ( distances[pointIndex] > LMAP_PLANE_EPSILON ) sides[pointIndex] = SIDE_FRONT;
		else sides[pointIndex] = SIDE_ON;
	}
	sides[pointIndex] = sides[0];
	ptCount = 0;
	for ( pointIndex = 0; pointIndex < w->ptCount; pointIndex++ )
	{
		p0 = w->pts[pointIndex];
		if ( sides[pointIndex] == SIDE_ON )
		{
			bcsanityCheck( ptCount, ptLimit );
			Vec3Copy( p0, points[ptCount] );
			ptCount++;
			continue;
		}
		if ( sides[pointIndex + 1] == SIDE_ON || sides[pointIndex + 1] == sides[pointIndex] ) continue;
		next = (pointIndex + 1) % w->ptCount;
		p1 = w->pts[next];
		bcsanityCheck( ptCount, ptLimit );
		for ( axis = 0; axis < 3; axis++ )
			points[ptCount][axis] = (distances[pointIndex] * p1[axis] - distances[next] * p0[axis]) / (distances[pointIndex] - distances[next]);
		ptCount++;
	}
	sanityCheckRange( ptCount, 1, ptLimit );
	return ptCount;
}

static bool HaveSameLightmapProjection( const triSurf_t *surf0, const triSurf_t *surf1, const vec2_t shift )
{
	if ( surf0->transient.lmap->vecs[0][3] != surf1->transient.lmap->vecs[0][3] + shift[0] ) return false;
	if ( surf0->transient.lmap->vecs[1][3] != surf1->transient.lmap->vecs[1][3] + shift[1] ) return false;
	if ( !Vec3Compare( surf0->transient.lmap->vecs[0], surf1->transient.lmap->vecs[0] ) ) return false;
	if ( !Vec3Compare( surf0->transient.lmap->vecs[1], surf1->transient.lmap->vecs[1] ) ) return false;
	return true;
}

static bool LightmapProjectedEdgesConflict( const LightmapProjectedPoint *a0, const LightmapProjectedPoint *a1, const LightmapProjectedPoint *b0, const LightmapProjectedPoint *b1 )
{
	vec3_t hit0;
	vec3_t hit1;
	float scale;
	float num0;
	float num1;
	float t0;
	float t1;
	scale = (a1->coords[0] - a0->coords[0]) * (b1->coords[1] - b0->coords[1]) - (a1->coords[1] - a0->coords[1]) * (b1->coords[0] - b0->coords[0]);
	if ( I_fabs( scale ) <= 0.00001f ) return false;
	num0 = (a0->coords[1] - b0->coords[1]) * (b1->coords[0] - b0->coords[0]) - (a0->coords[0] - b0->coords[0]) * (b1->coords[1] - b0->coords[1]);
	t0 = num0 / scale;
	if ( t0 < -0.00001f || t0 > 1.00001f ) return false;
	num1 = (a0->coords[1] - b0->coords[1]) * (a1->coords[0] - a0->coords[0]) - (a0->coords[0] - b0->coords[0]) * (a1->coords[1] - a0->coords[1]);
	t1 = num1 / scale;
	if ( t1 < -0.00001f || t1 > 1.00001f ) return false;
	Vec3Lerp( a0->xyz, a1->xyz, t0, hit0 );
	Vec3Lerp( b0->xyz, b1->xyz, t1, hit1 );
	if ( Vec3CompareCustomEpsilon( hit0, hit1, 0.1f ) ) return false;
	return true;
}

static bool LightmapSurfsConflict( const triSurf_t *surf0, const triSurf_t *surf1, const vec2_t shift )
{
	LightmapProjectedPoint points[2][LMAP_POINT_LIMIT];
	unsigned int pointIndex;
	unsigned int pointCounts[2];
	unsigned int prev0;
	unsigned int cur0;
	unsigned int prev1;
	unsigned int cur1;
	assert( surf0 );
	assert( surf1 );
	assert( surf0 != surf1 );
	assert( GetTrisTransientMode() == TRIS_TRANSIENT_LMAP );
	if ( HaveSameLightmapProjection( surf0, surf1, shift ) ) return false;
	pointCounts[0] = surf0->w->ptCount;
	for ( pointIndex = 0; pointIndex < pointCounts[0]; pointIndex++ )
	{
		points[0][pointIndex].coords[0] = Vec3Dot( surf0->w->pts[pointIndex], surf0->transient.lmap->vecs[0] ) + surf0->transient.lmap->vecs[0][3];
		points[0][pointIndex].coords[1] = Vec3Dot( surf0->w->pts[pointIndex], surf0->transient.lmap->vecs[1] ) + surf0->transient.lmap->vecs[1][3];
		Vec3Copy( surf0->w->pts[pointIndex], points[0][pointIndex].xyz );
	}
	pointCounts[1] = surf1->w->ptCount;
	for ( pointIndex = 0; pointIndex < pointCounts[1]; pointIndex++ )
	{
		points[1][pointIndex].coords[0] = Vec3Dot( surf1->w->pts[pointIndex], surf1->transient.lmap->vecs[0] ) + surf1->transient.lmap->vecs[0][3] + shift[0];
		points[1][pointIndex].coords[1] = Vec3Dot( surf1->w->pts[pointIndex], surf1->transient.lmap->vecs[1] ) + surf1->transient.lmap->vecs[1][3] + shift[1];
		Vec3Copy( surf1->w->pts[pointIndex], points[1][pointIndex].xyz );
	}
	for ( prev1 = pointCounts[1] - 1, cur1 = 0; cur1 < pointCounts[1]; prev1 = cur1, cur1++ )
	{
		for ( prev0 = pointCounts[0] - 1, cur0 = 0; cur0 < pointCounts[0]; prev0 = cur0, cur0++ )
		{
			if ( LightmapProjectedEdgesConflict( &points[0][prev0], &points[0][cur0], &points[1][prev1], &points[1][cur1] ) ) return true;
		}
	}
	return false;
}

static bool LightmapGroupsCanMerge( const triSurf_t *surf0, const triSurf_t *surf1, const vec2_t shift )
{
	triSurf_t *s1;
	vec2_t shiftedBounds[2];
	ValidateLightmapGroup( surf0->transient.lmap->group );
	ValidateLightmapGroup( surf1->transient.lmap->group );
	MarkLightmapGroupPair( surf0->transient.lmap->group, surf1->transient.lmap->group );
	for ( s1 = surf1->transient.lmap->group->firstSurf; s1; s1 = s1->transient.lmap->nextInGroup )
	{
		triSurf_t *s0;
		Vec2Add( s1->transient.lmap->bounds[0], shift, shiftedBounds[0] );
		Vec2Add( s1->transient.lmap->bounds[1], shift, shiftedBounds[1] );
		for ( s0 = surf0->transient.lmap->group->firstSurf; s0; s0 = s0->transient.lmap->nextInGroup )
		{
			if ( Vec3Dot( s0->props->plane, s1->props->plane ) < -0.999f && I_fabs( s0->props->plane[3] + s1->props->plane[3] ) < LMAP_PLANE_EPSILON ) return false;
			if ( !BoundsOverlap2D( s0->transient.lmap->bounds[0], s0->transient.lmap->bounds[1], shiftedBounds[0], shiftedBounds[1] ) ) continue;
			if ( s0 == surf0 && s1 == surf1 ) continue;
			if ( LightmapSurfsConflict( s0, s1, shift ) ) return false;
		}
	}
	return true;
}

static void TryMergeCoplanarLightmapSurfs( triSurf_t *surf0, triSurf_t *surf1 )
{
	bool haveShift;
	vec2_t lmapShift;
	haveShift = false;
	if ( !FindLightmapSharedShift( surf0, surf1, &haveShift, lmapShift ) ) return;
	if ( haveShift ) Vec2Negate( lmapShift, lmapShift );
	if ( !FindLightmapSharedShift( surf1, surf0, &haveShift, lmapShift ) ) return;
	if ( !haveShift ) return;
	if ( !LightmapGroupsCanMerge( surf0, surf1, lmapShift ) ) return;
	assert( GetTrisTransientMode() == TRIS_TRANSIENT_LMAP );
	MergeLightmapGroups( surf0->transient.lmap->group, surf1->transient.lmap->group, lmapShift );
	ValidateTriSurfLightmap( surf0 );
	ValidateTriSurfLightmap( surf1 );
}

static bool CanMergeLightmapNormals( const triSurf_t *surf0, const triSurf_t *surf1 )
{
	float dot;
	dot = Vec3Dot( surf0->props->plane, surf1->props->plane );
	if ( dot >= 0.984f ) return true;
	if ( dot <= smoothAngle - 0.001f ) return false;
	if ( surf0->props->ds->cullgroup == 0 || surf1->props->ds->cullgroup == 0 ) return false;
	if ( surf0->props->ds->cullgroup == 2 && surf1->props->ds->cullgroup == 2 ) return false;
	return true;
}

static void TryMergeClippedLightmapSurfs( triSurf_t *surf0, triSurf_t *surf1, const float distances[2][LMAP_POINT_LIMIT] )
{
	vec3_t pointList[2][LMAP_POINT_LIMIT];
	vec3_t segs[2][2];
	int totals[2];
	int side;
	int pointIndex;
	bool haveShift;
	vec2_t shiftVec;
	if ( !CanMergeLightmapNormals( surf0, surf1 ) ) return;
	totals[0] = CollectLightmapPlanePoints( surf0->w, distances[0], pointList[0], LMAP_POINT_LIMIT );
	totals[1] = CollectLightmapPlanePoints( surf1->w, distances[1], pointList[1], LMAP_POINT_LIMIT );
	for ( side = 0; side < 2; side++ )
	{
		Vec3Copy( pointList[side][0], segs[side][0] );
		Vec3Copy( pointList[side][0], segs[side][1] );
		for ( pointIndex = 1; pointIndex < totals[side]; pointIndex++ ) AddPointToBounds( pointList[side][pointIndex], segs[side][0], segs[side][1] );
	}
	if ( !BoundsOverlapEpsilon( segs[0][0], segs[0][1], segs[1][0], segs[1][1], LMAP_PLANE_EPSILON ) ) return;
	haveShift = false;
	for ( side = 0; side < 2; side++ )
	{
		for ( pointIndex = 0; pointIndex < totals[side]; pointIndex++ )
		{
			if ( !ValidateLightmapShift( pointList[side][pointIndex], surf1->transient.lmap->vecs, surf0->transient.lmap->vecs, haveShift, shiftVec ) ) return;
			haveShift = true;
		}
	}
	if ( !LightmapGroupsCanMerge( surf0, surf1, shiftVec ) ) return;
	assert( GetTrisTransientMode() == TRIS_TRANSIENT_LMAP );
	MergeLightmapGroups( surf0->transient.lmap->group, surf1->transient.lmap->group, shiftVec );
	ValidateTriSurfLightmap( surf0 );
	ValidateTriSurfLightmap( surf1 );
}

static void TryMergeLightmapSurfPair( triSurf_t *surf0, triSurf_t *surf1 )
{
	float distTable[2][LMAP_POINT_LIMIT];
	float minDist[2];
	float maxDist[2];
	ValidateTriSurfLightmap( surf0 );
	ValidateTriSurfLightmap( surf1 );
	WindingPlaneDistances( surf0->w, surf1->props->plane, distTable[0], &minDist[0], &maxDist[0] );
	if ( maxDist[0] < -LMAP_PLANE_EPSILON || minDist[0] > LMAP_PLANE_EPSILON ) return;
	if ( maxDist[0] <= LMAP_PLANE_EPSILON && minDist[0] >= -LMAP_PLANE_EPSILON )
	{
		TryMergeCoplanarLightmapSurfs( surf0, surf1 );
		return;
	}
	WindingPlaneDistances( surf1->w, surf0->props->plane, distTable[1], &minDist[1], &maxDist[1] );
	if ( maxDist[1] < -LMAP_PLANE_EPSILON || minDist[1] > LMAP_PLANE_EPSILON ) return;
	if ( maxDist[1] <= LMAP_PLANE_EPSILON && minDist[1] >= -LMAP_PLANE_EPSILON )
	{
		TryMergeCoplanarLightmapSurfs( surf0, surf1 );
		return;
	}
	TryMergeClippedLightmapSurfs( surf0, surf1, distTable );
}

static void CheckLightmapNeighbor( triSurf_t *surf )
{
	assert( GetTrisTransientMode() == TRIS_TRANSIENT_LMAP );
	assert( surf );
	assert( surf->transient.lmap );
	assert( trisLmapGlob.surf );
	assert( trisLmapGlob.surf->transient.lmap );
	if ( surf->transient.lmap->group == trisLmapGlob.surf->transient.lmap->group ) return;
	assert( surf->transient.lmap->group->id != trisLmapGlob.surf->transient.lmap->group->id );
	if ( LightmapGroupsHavePairFlag( surf->transient.lmap->group, trisLmapGlob.surf->transient.lmap->group ) ) return;
	if ( trisLmapGlob.surf->props->ds->lightmapInfo != surf->props->ds->lightmapInfo ) return;
	if ( trisLmapGlob.surf->props->ds->primaryLightIndex != surf->props->ds->primaryLightIndex ) return;
	TryMergeLightmapSurfPair( surf, trisLmapGlob.surf );
}

bool SurfaceHasLightmap( const triSurfProps_t *props )
{
	const triPropsLink_t *link;
	if ( !props->coalesceChain ) return (props->ds->mtlTex->info.gameFlags & 2) != 0;
	for ( link = props->coalesceChain; link; link = link->next )
	{
		if ( SurfaceHasLightmap( link->props ) ) return true;
	}
	return false;
}

static bool LightmapSurfLess( const triSurf_t *surf0, const triSurf_t *surf1 )
{
	const char *name0;
	const char *name1;
	float area0;
	float area1;
	if ( surf0->props->ds->lightmapInfo != surf1->props->ds->lightmapInfo )
	{
		name0 = Material_GetName( surf0->props->ds->lightmapInfo );
		name1 = Material_GetName( surf1->props->ds->lightmapInfo );
		return strcmp( name0, name1 ) < 0;
	}
	if ( surf0->mins[0] < surf1->mins[0] ) return true;
	if ( surf0->mins[0] > surf1->mins[0] ) return false;
	if ( surf0->mins[1] < surf1->mins[1] ) return true;
	if ( surf0->mins[1] > surf1->mins[1] ) return false;
	if ( surf0->mins[2] < surf1->mins[2] ) return true;
	if ( surf0->mins[2] > surf1->mins[2] ) return false;
	if ( surf0->maxs[0] < surf1->maxs[0] ) return true;
	if ( surf0->maxs[0] > surf1->maxs[0] ) return false;
	if ( surf0->maxs[1] < surf1->maxs[1] ) return true;
	if ( surf0->maxs[1] > surf1->maxs[1] ) return false;
	if ( surf0->maxs[2] < surf1->maxs[2] ) return true;
	if ( surf0->maxs[2] > surf1->maxs[2] ) return false;
	area0 = WindingAreaWithKnownNormal( surf0->w, surf0->props->plane );
	area1 = WindingAreaWithKnownNormal( surf1->w, surf1->props->plane );
	if ( area0 > area1 ) return true;
	if ( area0 < area1 ) return false;
	if ( surf0->w->ptCount < surf1->w->ptCount ) return true;
	if ( surf0->w->ptCount > surf1->w->ptCount ) return false;
	if ( surf0->props->ds->mapName < surf1->props->ds->mapName ) return true;
	if ( surf0->props->ds->mapName > surf1->props->ds->mapName ) return false;
	if ( surf0->props->ds->brushnum < surf1->props->ds->brushnum ) return true;
	if ( surf0->props->ds->brushnum > surf1->props->ds->brushnum ) return false;
	return surf0 < surf1;
}

static triSurf_t *SortLightmapSurfList( triSurf_t *list, unsigned int count )
{
	triSurf_t *list0;
	triSurf_t *list1;
	triSurf_t **lastPtr;
	unsigned int counts[2];
	assertWithInt( count > 0, count );
	if ( count == 1 ) return list;
	list0 = list;
	list1 = list;
	for ( counts[0] = 0; counts[0] != count >> 1; counts[0]++ ) list1 = list1->visGroupNext;
	counts[1] = count - counts[0];
	list0 = SortLightmapSurfList( list0, counts[0] );
	list1 = SortLightmapSurfList( list1, counts[1] );
	lastPtr = &list;
	while ( counts[0] || counts[1] )
	{
		if ( counts[0] && (!counts[1] || LightmapSurfLess( list0, list1 )) )
		{
			*lastPtr = list0;
			list0 = list0->visGroupNext;
			counts[0]--;
		}
		else
		{
			*lastPtr = list1;
			list1 = list1->visGroupNext;
			counts[1]--;
		}
		lastPtr = &(*lastPtr)->visGroupNext;
	}
	*lastPtr = NULL;
	return list;
}

void LinkLightmapSurfsInBounds( triSurf_t *list, const vec3_t mins, const vec3_t maxs )
{
	triSurf_t *surf;
	for ( surf = list; surf; surf = surf->visGroupNext )
	{
		if ( !SurfaceHasLightmap( surf->props ) ) continue;
		if ( !BoundsOverlap( mins, maxs, surf->mins, surf->maxs ) ) continue;
		trisLmapGlob.surf = surf;
		ForEachTriSurfInBounds( surf->mins, surf->maxs, CheckLightmapNeighbor );
	}
}

void AddTriSurfLightmapGroups( triSurf_t *list )
{
	triSurf_t *surf;
	for ( surf = list; surf; surf = surf->visGroupNext )
	{
		if ( SurfaceHasLightmap( surf->props ) ) LinkTriSurfIntoGridTree( surf );
	}
}

static void CollectLightmapSurf( triSurf_t *surf, bool selected )
{
	if ( surf->transient.lmap ) trisLmapGlob.surfArray[trisLmapGlob.surfCountLmap++] = surf;
	else trisLmapGlob.surfCountNoLmap++;
}

static int __cdecl CompareLightmapSurfGroups( const void *a0, const void *a1 )
{
	triSurf_t *surf[2];
	int diff;
	surf[0] = *(triSurf_t *const *)a0;
	surf[1] = *(triSurf_t *const *)a1;
	diff = surf[0]->props - surf[1]->props;
	if ( diff ) return diff;
	assert( surf[0]->transient.lmap );
	assert( surf[1]->transient.lmap );
	diff = surf[0]->transient.lmap->group - surf[1]->transient.lmap->group;
	return diff;
}

void FinishTriSurfLightmapGroups()
{
	int surfCount;
	int surfIndex;
	int index;
	triSurfProps_t *propsBase;
	triSurfProps_t *surfProps;
	LightmapGroup *group;
	surfCount = GetTriSurfCount();
	trisLmapGlob.surfArray = new triSurf_t *[surfCount];
	trisLmapGlob.surfCountLmap = 0;
	trisLmapGlob.surfCountNoLmap = 0;
	ForEachTriSurf( CollectLightmapSurf, NULL );
	assertMsg( trisLmapGlob.surfCountLmap + trisLmapGlob.surfCountNoLmap == surfCount, "%i, %i", trisLmapGlob.surfCountLmap + trisLmapGlob.surfCountNoLmap, surfCount );
	qsort( trisLmapGlob.surfArray, trisLmapGlob.surfCountLmap, sizeof( trisLmapGlob.surfArray[0] ), CompareLightmapSurfGroups );
	for ( surfIndex = 0; surfIndex < trisLmapGlob.surfCountLmap; surfIndex = index )
	{
		propsBase = trisLmapGlob.surfArray[surfIndex]->props;
		surfProps = propsBase;
		assert( trisLmapGlob.surfArray[surfIndex]->transient.lmap );
		group = trisLmapGlob.surfArray[surfIndex]->transient.lmap->group;
		index = surfIndex + 1;
		while ( index < trisLmapGlob.surfCountLmap && trisLmapGlob.surfArray[index]->props == propsBase )
		{
			if ( trisLmapGlob.surfArray[index]->transient.lmap->group != group )
			{
				surfProps = CopyTriSurfProps( propsBase );
				group = trisLmapGlob.surfArray[index]->transient.lmap->group;
			}
			trisLmapGlob.surfArray[index]->props = surfProps;
			index++;
		}
	}
	delete[] trisLmapGlob.surfArray;
	trisLmapGlob.surfArray = NULL;
}

static void ClearLightmapSpanRect( int minX, int minY, int clearMinX, int clearMinY, int clearMaxX, int clearMaxY )
{
	int x;
	int y;
	for ( y = clearMinY; y <= clearMaxY; y++ )
	{
		for ( x = clearMinX; x <= clearMaxX; x++ )
		{
			trisLmapGlob.span[x + y * LMAP_WIDTH_MIN].w = 0;
			trisLmapGlob.span[x + y * LMAP_WIDTH_MIN].h = 0;
		}
		for ( x = clearMinX - 1; x >= minX && trisLmapGlob.span[x + y * LMAP_WIDTH_MIN].w > 0; x-- ) trisLmapGlob.span[x + y * LMAP_WIDTH_MIN].w = clearMinX - x;
	}
	for ( x = clearMinX; x <= clearMaxX; x++ )
	{
		for ( y = clearMinY - 1; y >= minY && trisLmapGlob.span[x + y * LMAP_WIDTH_MIN].h > 0; y-- ) trisLmapGlob.span[x + y * LMAP_WIDTH_MIN].h = clearMinY - y;
	}
}

static int LightmapRectangleCost( int w, int h )
{
	return w * h + w + h;
}

static bool FindLightmapReclaimRectangle( int x, int y, int *bestW, int *bestH, int *bestCost )
{
	bool foundOk;
	int w;
	int h;
	int score;
	foundOk = false;
	w = INT_MAX;
	for ( h = 1; h <= trisLmapGlob.span[x + y * LMAP_WIDTH_MIN].h; h++ )
	{
		w = I_min( w, trisLmapGlob.span[x + (y + h - 1) * LMAP_WIDTH_MIN].w );
		if ( h < 2 ) continue;
		if ( w < 2 ) return foundOk;
		score = LightmapRectangleCost( w, h );
		if ( *bestCost <= score )
		{
			*bestCost = score;
			*bestW = w;
			*bestH = h;
			foundOk = true;
		}
	}
	return foundOk;
}

static void ReclaimUnusedLightmapSpace( int lightmapIndex, int minX, int minY, int maxX, int maxY )
{
	int x;
	int y;
	int bestX;
	int bestY;
	int bestW;
	int bestH;
	int bestCost;
	for ( ; ; )
	{
		bestW = 2;
		bestH = 2;
		bestCost = LightmapRectangleCost( bestW, bestH );
		bestX = -1;
		bestY = -1;
		for ( y = minY; y <= maxY; y++ )
		{
			for ( x = minX; x <= maxX; x++ )
			{
				if ( LightmapRectangleCost( trisLmapGlob.span[x + y * LMAP_WIDTH_MIN].w, trisLmapGlob.span[x + y * LMAP_WIDTH_MIN].h ) < bestCost ) continue;
				if ( FindLightmapReclaimRectangle( x, y, &bestW, &bestH, &bestCost ) )
				{
					bestX = x;
					bestY = y;
				}
			}
		}
		if ( bestX == -1 ) return;
		ClearLightmapSpanRect( minX, minY, bestX, bestY, bestX + bestW - 1, bestY + bestH - 1 );
		AddLightmapBlock( lightmapIndex, bestX, bestY, bestW, bestH );
	}
}

static void ProjectLightmapPoint( const vec3_t point, const vec4_t vecs[2], vec2_t coords )
{
	coords[0] = Vec3Dot( point, vecs[0] ) + vecs[0][3];
	coords[1] = Vec3Dot( point, vecs[1] ) + vecs[1][3];
}

void TriangleLightmapBounds( const vec4_t vecs[2], const vec3_t point0, const vec3_t point1, const vec3_t point2, vec2_t bounds[2] )
{
	vec2_t coords;
	ProjectLightmapPoint( point0, vecs, coords );
	Vec2Copy( coords, bounds[0] );
	Vec2Copy( coords, bounds[1] );
	ProjectLightmapPoint( point1, vecs, coords );
	AddPointToBounds2D( coords, bounds[0], bounds[1] );
	ProjectLightmapPoint( point2, vecs, coords );
	AddPointToBounds2D( coords, bounds[0], bounds[1] );
}

void WindingLightmapBounds( const vec4_t vecs[2], const winding_t *w, vec2_t bounds[2] )
{
	unsigned int pointIndex;
	vec2_t coords;
	ClearBounds2D( bounds[0], bounds[1] );
	for ( pointIndex = 0; pointIndex < w->ptCount; pointIndex++ )
	{
		coords[0] = Vec3Dot( w->pts[pointIndex], vecs[0] ) + vecs[0][3];
		coords[1] = Vec3Dot( w->pts[pointIndex], vecs[1] ) + vecs[1][3];
		AddPointToBounds2D( coords, bounds[0], bounds[1] );
	}
}

static void MarkLightmapBoundsUsed( const vec2_t mins, const vec2_t maxs )
{
	int minX;
	int minY;
	int maxX;
	int maxY;
	minX = I_max( LightmapMinPixel( mins[0] ), 0 );
	minY = I_max( LightmapMinPixel( mins[1] ), 0 );
	maxX = I_min( LightmapMaxPixel( maxs[0] ), LMAP_WIDTH_MIN - 1 );
	maxY = I_min( LightmapMaxPixel( maxs[1] ), LMAP_HEIGHT_MIN - 1 );
	ClearLightmapSpanRect( trisLmapGlob.reclaimX, trisLmapGlob.reclaimY, minX, minY, maxX, maxY );
}

static void MarkLightmapTriUsed( const winding_t *w, const winding_t *wOrig, const triSurfProps_t *props, int i0, int i1, int i2, int visGroupIndex )
{
	vec2_t bounds[2];
	TriangleLightmapBounds( props->lmapVecs, w->pts[i0], w->pts[i1], w->pts[i2], bounds );
	MarkLightmapBoundsUsed( bounds[0], bounds[1] );
}

static void ReclaimLightmapGroupSpace( LightmapGroup *group, int lightmapIndex, int minX, int minY, int w, int h, qboolean isTransposed )
{
	int maxX;
	int maxY;
	int x;
	int y;
	triSurf_t *surf;
	vec2_t bounds[2];
	byte *pixel;
	assertRange( w, LMAP_RECLAIM_SIZE, LMAP_WIDTH_MIN );
	assertRange( h, LMAP_RECLAIM_SIZE, LMAP_HEIGHT_MIN );
	maxX = minX + (isTransposed ? h : w) - 1;
	maxY = minY + (isTransposed ? w : h) - 1;
	if ( maxX > LIGHTMAP_SIZE ) maxX = LIGHTMAP_SIZE;
	if ( maxY >= LIGHTMAP_SIZE ) maxY = LIGHTMAP_SIZE - 1;
	for ( y = minY; y <= maxY; y++ )
	{
		for ( x = minX; x <= maxX; x++ )
		{
			trisLmapGlob.span[x + y * LMAP_WIDTH_MIN].w = maxX - x + 1;
			trisLmapGlob.span[x + y * LMAP_WIDTH_MIN].h = maxY - y + 1;
		}
	}
	trisLmapGlob.reclaimX = minX;
	trisLmapGlob.reclaimY = minY;
	for ( surf = group->firstSurf; surf; surf = surf->transient.lmap->nextInGroup )
	{
		trisLmapGlob.reclaimVecs = surf->props->lmapVecs;
		PreprocessTriSurfForTesselation( surf );
		if ( !TesselateTriSurf( surf, 0, MarkLightmapTriUsed ) )
		{
			WindingLightmapBounds( surf->props->lmapVecs, surf->w, bounds );
			MarkLightmapBoundsUsed( bounds[0], bounds[1] );
		}
	}
	if ( debugLightmaps )
	{
		for ( y = minY; y <= maxY; y++ )
		{
			for ( x = minX; x <= maxX; x++ )
			{
				assert( (trisLmapGlob.span[x + y * LMAP_WIDTH_MIN].w != 0) == (trisLmapGlob.span[x + y * LMAP_WIDTH_MIN].h != 0) );
				if ( trisLmapGlob.span[x + y * LMAP_WIDTH_MIN].w )
				{
					pixel = &lightBytes[lightmapIndex * (LIGHTMAP_SIZE * LIGHTMAP_SIZE * 4 * 3) + (x + y * LIGHTMAP_SIZE) * 4];
					Byte4SetBgra( pixel, 0, 0, 0, 0 );
					pixel = &lightBytes[lightmapIndex * (LIGHTMAP_SIZE * LIGHTMAP_SIZE * 4 * 3) + (x + (y + LIGHTMAP_SIZE) * LIGHTMAP_SIZE) * 4];
					Byte4SetBgra( pixel, 0, 0, 0, 0 );
				}
			}
		}
	}
	ReclaimUnusedLightmapSpace( lightmapIndex, minX, minY, maxX, maxY );
}

static int LightmapVectorsMatch( const vec4_t v0, const vec4_t v1 )
{
	return Vec4CompareCustomEpsilon( v0, v1, LMAP_COORD_EPSILON );
}

static int LightmapPropsNeedCopy( const triSurfProps_t *props, int lmapGroupId, int lmapIndex, const vec4_t sVec, const vec4_t tVec )
{
	if ( props->lyrMtlDescIndex == -1 ) return 0;
	if ( props->lyrMtlDescIndex != lmapGroupId ) return 1;
	if ( props->lmapIndex != LIGHTMAP_NONE && props->lmapIndex != lmapIndex ) return 1;
	if ( !LightmapVectorsMatch( sVec, props->lmapVecs[0] ) || !LightmapVectorsMatch( tVec, props->lmapVecs[1] ) ) return 1;
	return 0;
}

static triSurfProps_t *AssignLightmapProps( triSurfProps_t *props, int lmapGroupId, int lmapIndex, const vec4_t sVec, const vec4_t tVec, int x, int y, int w, int h )
{
	bcassert( lmapIndex, LIGHTMAP_NONE );
	if ( LightmapPropsNeedCopy( props, lmapGroupId, lmapIndex, sVec, tVec ) )
	{
		props = CopyTriSurfProps( props );
		props->lmapIndex = LIGHTMAP_NONE;
	}
	assert( props->lmapIndex == LIGHTMAP_NONE || props->lmapIndex == lmapIndex );
	props->lyrMtlDescIndex = lmapGroupId;
	props->lmapIndex = lmapIndex;
	Vec4Copy( sVec, props->lmapVecs[0] );
	Vec4Copy( tVec, props->lmapVecs[1] );
	return props;
}

// Records that a lightmap group could not be allocated and yields the status to return.
#define LIGHTMAP_ALLOC_STATUS( status )	( lightmapAllocFailed = lightmapAllocFailed || (status) != 0, (status) )

static int AllocateLightmapForGroup( LightmapGroup *group )
{
	int w;
	int h;
	int lmapIdx;
	int x;
	int y;
	qboolean isTransposed;
	int sAxis;
	int tAxis;
	vec2_t shift;
	triSurf_t *surf;
	mapDrawSurface_t *ds;
	ExpandLightmapBounds( -LMAP_BOUNDS_EPSILON, group->bounds );
	w = LightmapPixelExtent( group->bounds[0][0], group->bounds[1][0] );
	h = LightmapPixelExtent( group->bounds[0][1], group->bounds[1][1] );
	if ( w > LMAP_WIDTH_MIN || h > LMAP_HEIGHT_MIN )
	{
		for ( surf = group->firstSurf; surf; surf = surf->transient.lmap->nextInGroup )
		{
			ds = surf->props->ds;
			PrintWindingMapError( 1, surf->w, ds->mapName, ds->entitynum, ds->brushnum, "Lightmap %ix%i is larger than %ix%i for the surface '%s'.  Try breaking up this specific surface or a samplescale of at least %.1lf.", w, h, LMAP_WIDTH_MIN, LMAP_HEIGHT_MIN, Material_GetName( ds->mtlTex ), ceil( (float)(I_fmax( w * (1.0 / LIGHTMAP_SIZE), h * (1.0 / LIGHTMAP_SIZE) ) * 10.0 / sampleScale) ) * 0.1f );
		}
		return LIGHTMAP_ALLOC_STATUS( 1 );
	}
	if ( !AllocLightmapRectangle( w, h, &lmapIdx, &x, &y, &isTransposed ) )
	{
		Error( "lightmap allocation failed... may be out of lightmap memory" );
		return LIGHTMAP_ALLOC_STATUS( 2 );
	}
	if ( isTransposed )
	{
		sAxis = 1;
		tAxis = 0;
	}
	else
	{
		sAxis = 0;
		tAxis = 1;
	}
	shift[0] = (float)(x - LightmapMinPixel( group->bounds[0][sAxis] )) / LIGHTMAP_SIZE;
	shift[1] = (float)(y - LightmapMinPixel( group->bounds[0][tAxis] )) / LIGHTMAP_SIZE;
	for ( surf = group->firstSurf; surf; surf = surf->transient.lmap->nextInGroup )
	{
		assertWithInt( surf->props->lmapIndex == LIGHTMAP_NONE || surf->transient.lmap->group == group, surf->props->lmapIndex );
		surf->transient.lmap->vecs[sAxis][3] += shift[0];
		surf->transient.lmap->vecs[tAxis][3] += shift[1];
		surf->props = AssignLightmapProps( surf->props, group->id, lmapIdx, surf->transient.lmap->vecs[sAxis], surf->transient.lmap->vecs[tAxis], x, y, isTransposed ? h : w, isTransposed ? w : h );
#ifndef NDEBUG
		unsigned int pointIndex;
		vec2_t lmapCoord;
		for ( pointIndex = 0; pointIndex < surf->w->ptCount; pointIndex++ )
		{
			lmapCoord[0] = Vec3Dot( surf->w->pts[pointIndex], surf->props->lmapVecs[0] ) + surf->props->lmapVecs[0][3];
			lmapCoord[1] = Vec3Dot( surf->w->pts[pointIndex], surf->props->lmapVecs[1] ) + surf->props->lmapVecs[1][3];
			lmapCoord[0] *= LIGHTMAP_SIZE;
			lmapCoord[1] *= LIGHTMAP_SIZE;
			assertFloatRange( lmapCoord[0], x, x + (isTransposed ? h : w) );
			assertFloatRange( lmapCoord[1], y, y + (isTransposed ? w : h) );
		}
#endif
	}
	if ( w >= LMAP_RECLAIM_SIZE && h >= LMAP_RECLAIM_SIZE ) ReclaimLightmapGroupSpace( group, lmapIdx, x, y, w, h, isTransposed );
	return LIGHTMAP_ALLOC_STATUS( 0 );
}

static int SurfaceLightmapCost( const triSurf_t *surf )
{
	int w;
	int h;
	if ( !surf ) return 0;
	w = LightmapPixelExtent( surf->transient.lmap->group->bounds[0][0], surf->transient.lmap->group->bounds[1][0] );
	h = LightmapPixelExtent( surf->transient.lmap->group->bounds[0][1], surf->transient.lmap->group->bounds[1][1] );
	return LightmapRectangleCost( w, h );
}

static triSurf_t *SortMaterialLightmapSurfs( triSurf_t *list, int count )
{
	triSurf_t *list0;
	triSurf_t *list1;
	int counts[2];
	triSurf_t **lastPtr;
	int cost0;
	int cost1;
	assertWithInt( count > 0, count );
	if ( count == 1 ) return list;
	list0 = list;
	list1 = list;
	for ( counts[0] = 0; counts[0] != count / 2; counts[0]++ ) list1 = list1->transient.lmap->nextInMaterial;
	counts[1] = count - counts[0];
	list0 = SortMaterialLightmapSurfs( list0, counts[0] );
	list1 = SortMaterialLightmapSurfs( list1, counts[1] );
	lastPtr = &list;
	cost0 = SurfaceLightmapCost( list0 );
	cost1 = SurfaceLightmapCost( list1 );
	while ( counts[0] || counts[1] )
	{
		if ( counts[0] && (!counts[1] || cost0 > cost1) )
		{
			*lastPtr = list0;
			list0 = list0->transient.lmap->nextInMaterial;
			counts[0]--;
			cost0 = SurfaceLightmapCost( list0 );
		}
		else
		{
			*lastPtr = list1;
			list1 = list1->transient.lmap->nextInMaterial;
			counts[1]--;
			cost1 = SurfaceLightmapCost( list1 );
		}
		lastPtr = &(*lastPtr)->transient.lmap->nextInMaterial;
	}
	*lastPtr = NULL;
	return list;
}

static triSurf_t *SortMaterialLightmapList( triSurf_t *list )
{
	int count;
	triSurf_t *surf;
	count = 0;
	for ( surf = list; surf; surf = surf->transient.lmap->nextInMaterial ) count++;
	assertWithInt( count > 0, count );
	return SortMaterialLightmapSurfs( list, count );
}

static void BucketLightmapSurfByMaterial( triSurf_t *surf, bool selected )
{
	int sortedMtlIndex;
	assert( surf );
	assert( surf->props );
	if ( !SurfaceHasLightmap( surf->props ) ) return;
	assert( surf->transient.lmap );
	assert( surf->transient.lmap->group );
	ValidateTriSurfLightmap( surf );
	for ( sortedMtlIndex = 0; sortedMtlIndex < trisLmapGlob.sortedMtlCount; sortedMtlIndex++ )
	{
		if ( trisLmapGlob.sortedMtl[sortedMtlIndex]->props->ds->mtlTex == surf->props->ds->mtlTex )
		{
			surf->transient.lmap->nextInMaterial = trisLmapGlob.sortedMtl[sortedMtlIndex];
			trisLmapGlob.sortedMtl[sortedMtlIndex] = surf;
			return;
		}
	}
	if ( sortedMtlIndex == MAX_LIGHTMAP_MATERIALS )
	{
		PrintMaterialList();
		Error( "Map uses more than %i unique materials\n", sortedMtlIndex );
	}
	sanityCheck( sortedMtlIndex == trisLmapGlob.sortedMtlCount );
	trisLmapGlob.sortedMtlCount++;
	trisLmapGlob.sortedMtl[sortedMtlIndex] = surf;
	surf->transient.lmap->nextInMaterial = NULL;
}

static int __cdecl CompareMaterialLightmapCosts( const void *a0, const void *a1 )
{
	triSurf_t *surf[2];
	int cost0;
	int cost1;
	surf[0] = *(triSurf_t *const *)a0;
	surf[1] = *(triSurf_t *const *)a1;
	cost0 = SurfaceLightmapCost( surf[0] );
	cost1 = SurfaceLightmapCost( surf[1] );
	return cost1 - cost0;
}

int LightmapAllocationFailed()
{
	return lightmapAllocFailed && !MapHasErrors();
}

void AssignTriSurfLightmaps()
{
	int sortedMtlIndex;
	int allocatedGroupCount;
	triSurf_t *surf;
	int materialLightmapCount;
	assert( GetTrisTransientMode() == TRIS_TRANSIENT_LMAP );
	trisLmapGlob.sortedMtlCount = 0;
	memset( trisLmapGlob.sortedMtl, 0, sizeof( trisLmapGlob.sortedMtl ) );
	ForEachTriSurf( BucketLightmapSurfByMaterial, NULL );
	for ( sortedMtlIndex = 0; sortedMtlIndex < trisLmapGlob.sortedMtlCount; sortedMtlIndex++ ) trisLmapGlob.sortedMtl[sortedMtlIndex] = SortMaterialLightmapList( trisLmapGlob.sortedMtl[sortedMtlIndex] );
	qsort( trisLmapGlob.sortedMtl, trisLmapGlob.sortedMtlCount, sizeof( trisLmapGlob.sortedMtl[0] ), CompareMaterialLightmapCosts );
	trisLmapGlob.span = new LightmapSpan[LMAP_WIDTH_MIN * LMAP_HEIGHT_MIN];
	if ( !trisLmapGlob.span ) Error( "Out of memory" );
	allocatedGroupCount = 0;
	materialLightmapCount = 0;
	for ( sortedMtlIndex = 0; sortedMtlIndex < trisLmapGlob.sortedMtlCount; sortedMtlIndex++ )
	{
		for ( surf = trisLmapGlob.sortedMtl[sortedMtlIndex]; surf; surf = surf->transient.lmap->nextInMaterial )
		{
			if ( surf->props->lmapIndex == LIGHTMAP_NONE )
			{
				AllocateLightmapForGroup( surf->transient.lmap->group );
				assert( surf->props->lmapIndex != LIGHTMAP_NONE );
				allocatedGroupCount++;
			}
			AddAllowedLightmap( surf->props->lmapIndex );
			ValidateTriLmapCoords( surf->w, surf->props );
		}
		materialLightmapCount += FreeAllowedLightmaps();
	}
	delete[] trisLmapGlob.span;
	trisLmapGlob.span = NULL;
	FreeAllLightmapGroups();
	if ( MapHasErrors() ) Error( "Aborting due to lightmap errors" );
}

triSurf_t *GroupTriSurfsForLightmaps( triSurf_t *list, const vec3_t mins, const vec3_t maxs )
{
	triSurf_t *materialHeads[MAX_MAP_MATERIALS];
	triSurf_t *currentList;
	triSurf_t *remainingHead;
	triSurf_t *surf;
	triSurf_t *s;
	triSurf_t **curTail;
	triSurf_t **remTail;
	triSurf_t **outTail;
	MaterialRaw *mtl;
	unsigned int listCount;
	unsigned int idx;
	vec3_t groupMins;
	vec3_t groupMaxs;
	if ( !list ) return NULL;
	memset( materialHeads, 0, sizeof( materialHeads ) );
	do
	{
		ClearBounds( groupMins, groupMaxs );
		listCount = 0;
		mtl = list->props->ds->mtlTex;
		curTail = &currentList;
		remTail = &remainingHead;
		for ( surf = list; surf; surf = surf->visGroupNext )
		{
			if ( surf->props->ds->mtlTex == mtl )
			{
				*curTail = surf;
				curTail = &surf->visGroupNext;
				ExpandBounds( surf->mins, surf->maxs, groupMins, groupMaxs );
				listCount++;
			}
			else
			{
				*remTail = surf;
				remTail = &surf->visGroupNext;
			}
		}
		*curTail = NULL;
		*remTail = NULL;
		assert( listCount );
		assert( currentList );
		currentList = SortLightmapSurfList( currentList, listCount );
		for ( s = NULL, surf = currentList; surf; s = surf, surf = surf->visGroupNext ) surf->visGroupPrev = s;
		idx = GetMaterialIndex( mtl );
		materialHeads[idx] = currentList;
		BuildGridTree( groupMins, groupMaxs );
		for ( surf = currentList; surf; surf = surf->visGroupNext )
		{
			if ( !SurfaceHasLightmap( surf->props ) ) continue;
			assertMsg( surf->props->lmapIndex == LIGHTMAP_NONE, "%i, %i", surf->props->lmapIndex, LIGHTMAP_NONE );
			AllocLightmapGroupForSurf( surf );
			trisLmapGlob.surf = surf;
			ForEachTriSurfInBounds( surf->mins, surf->maxs, CheckLightmapNeighbor );
			LinkTriSurfIntoGridTree( surf );
			ValidateTriSurfLightmap( surf );
		}
		list = remainingHead;
	} while ( list );
	BuildGridTree( mins, maxs );
	ClearBounds( groupMins, groupMaxs );
	outTail = &list;
	for ( idx = 0; idx < MAX_MAP_MATERIALS; idx++ )
	{
		currentList = materialHeads[idx];
		if ( !currentList ) continue;
		LinkLightmapSurfsInBounds( currentList, groupMins, groupMaxs );
		currentList->visGroupPrev = *outTail;
		*outTail = currentList;
		surf = currentList;
		do
		{
			ExpandBounds( surf->mins, surf->maxs, groupMins, groupMaxs );
			if ( SurfaceHasLightmap( surf->props ) ) LinkTriSurfIntoGridTree( surf );
			outTail = &surf->visGroupNext;
			surf = surf->visGroupNext;
		} while ( surf );
	}
	return list;
}
