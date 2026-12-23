/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "qbsp.h"
#include "tris.h"
#include <float.h>
#include <stddef.h>

// Merge groups of coplanar triangle surfaces into concave windings with holes.
// Integer windings store point indices into a shared vertex map.

struct MergeGlobals
{
	bool (*GroupableCallback)( const triSurf_t *surf0, const triSurf_t *surf1 );
	int holeMode;
	triSurf_t **listHead;
	int checkCount;
	triSurf_t *checkSurf;
	triSurf_t **surfs;
	int surfLimit;
	int surfCount;
	vec3_t *vertMap;
	int vertCount;
};

static MergeGlobals mergeGlob = { 0 };

vec_t WindingAreaWithKnownNormal( const winding_t *w, const vec3_t normal );

int ColinearEdge( vec3_t pointA, vec3_t pointB, vec3_t lineEnd, vec_t tolerance );
void ClipTriWindingEpsilon( winding_t *in, winding_t *original, const vec3_t planeNormal, float planeDist, float epsilon, winding_t **front, winding_t **back );
void FixTJunctions( triSurf_t **surfs, int surfCount, triSurf_t *extraSurf );

int GetTrisTransientMode( void );
void InitTJunc( void );
void ShutdownTJunc( void );

bool WindingCornerIsConcave( const winding_t *w, int i0, int i1, int i2, const vec3_t normal );
winding_t *ClipWindingHullToOpaqueBrushes( winding_t *w, const mapDrawSurface_t *skipSurface, const vec3_t normal );
bool WindingHasUnoccludedFragment( winding_t *w );

static const vec3_t epsilonVec = { 0.01f, 0.01f, 0.01f };

#define MAX_WINDINGS_PER_CONCAVE_GROUP 0x8000
#define MAX_TRISURF_HOLES ((MAX_POINTS_ON_CONCAVE_WINDING - 3) / 5)

bool SegmentsCross2D( const float *a0, const float *a1, const float *b0, const float *b1, int axisX, int axisY )
{
	vec3_t dirA;
	vec3_t dirB;
	float sideB0;
	float sideB1;
	float sideA0;
	float sideA1;
	Vec3Sub( a1, a0, dirA );
	sideB0 = (b0[axisX] - a0[axisX]) * dirA[axisY] - (b0[axisY] - a0[axisY]) * dirA[axisX];
	sideB1 = (b1[axisX] - a0[axisX]) * dirA[axisY] - (b1[axisY] - a0[axisY]) * dirA[axisX];
	if ( sideB0 <= -0.001f && sideB1 <= -0.001f ) return false;
	if ( sideB0 >= 0.001f && sideB1 >= 0.001f ) return false;
	Vec3Sub( b1, b0, dirB );
	sideA0 = (a0[axisX] - b0[axisX]) * dirB[axisY] - (a0[axisY] - b0[axisY]) * dirB[axisX];
	sideA1 = (a1[axisX] - b0[axisX]) * dirB[axisY] - (a1[axisY] - b0[axisY]) * dirB[axisX];
	if ( sideA0 <= -0.001f && sideA1 <= -0.001f ) return false;
	if ( sideA0 >= 0.001f && sideA1 >= 0.001f ) return false;
	if ( Vec3CompareEpsilon( a0, b0 ) ) return false;
	if ( Vec3CompareEpsilon( a0, b1 ) ) return false;
	if ( Vec3CompareEpsilon( a1, b0 ) ) return false;
	if ( Vec3CompareEpsilon( a1, b1 ) ) return false;
	if ( sideB0 * sideB0 < 1.0f / 256 && sideB1 * sideB1 < 1.0f / 256 && sideA0 * sideA0 < 1.0f / 256 && sideA1 * sideA1 < 1.0f / 256 ) return false;
	return true;
}

bool EdgeCrossesWinding( const winding_t *w, const float *p0, const float *p1, int axisX, int axisY )
{
	int prev;
	int ptIdx;
	prev = w->ptCount - 1;
	for ( ptIdx = 0; ptIdx < w->ptCount; prev = ptIdx, ptIdx++ )
	{
		if ( SegmentsCross2D( w->pts[prev], w->pts[ptIdx], p0, p1, axisX, axisY ) ) return true;
	}
	return false;
}

static bool EdgeCrossesHoles( winding_t *const *holes, int holeCount, const float *p0, const float *p1, int axisX, int axisY )
{
	int		holeIndex;

	for ( holeIndex = 0; holeIndex < holeCount; holeIndex++ )
	{
		if ( EdgeCrossesWinding( holes[holeIndex], p0, p1, axisX, axisY ) )
			return true;
	}
	return false;
}

static bool FindWindingPinch( const winding_t *w, int *start0, int *start1, int *end0, int *end1 )
{
	int		cur;
	int		offset;
	int		index;
	int		next;
	int		prev;

	for ( cur = 0; cur < w->ptCount; cur++ )
	{
		for ( offset = 3; offset < w->ptCount - 3; offset++ )
		{
			index = (cur + offset) % w->ptCount;
			if ( Vec3CompareCustomEpsilon( w->pts[cur], w->pts[index], 0.1f ) )
			{
				next = (cur + 1) % w->ptCount;
				prev = (index + w->ptCount - 1) % w->ptCount;
				if ( Vec3CompareCustomEpsilon( w->pts[next], w->pts[prev], 0.1f ) )
					goto found;
			}
		}
	}
	return false;
found:
	*start0 = cur;
	*start1 = index;
	if ( !cur )
	{
		cur = w->ptCount - 1;
		index = (index + 1) % w->ptCount;
		while ( Vec3CompareCustomEpsilon( w->pts[cur], w->pts[index], 0.1f ) )
		{
			*start0 = cur;
			*start1 = index;
			cur--;
			index = (index + 1) % w->ptCount;
		}
	}
	do
	{
		*end0 = next;
		*end1 = prev;
		next = (next + 1) % w->ptCount;
		prev = (prev + w->ptCount - 1) % w->ptCount;
	} while ( *start0 != *end0 && Vec3CompareCustomEpsilon( w->pts[next], w->pts[prev], 0.1f ) );
	return true;
}

static void AppendWindingRange( const winding_t *src, int start, int end, winding_t *dst )
{
	int count;
	if ( start <= end )
	{
		count = end - start + 1;
		memcpy( dst->pts[dst->ptCount], src->pts[start], count * sizeof( vec3_t ) );
		dst->ptCount += count;
	}
	else
	{
		count = src->ptCount - start;
		memcpy( dst->pts[dst->ptCount], src->pts[start], count * sizeof( vec3_t ) );
		dst->ptCount += count;
		count = end + 1;
		memcpy( dst->pts[dst->ptCount], src->pts[0], count * sizeof( vec3_t ) );
		dst->ptCount += count;
	}
}

static void ExtractWindingArc( const winding_t *src, int start, int end, winding_t **dst )
{
	int num;
	num = end - start;
	if ( num < 0 ) num += src->ptCount;
	*dst = AllocWinding( num );
	(*dst)->ptCount = 0;
	int endIndex = (end + src->ptCount - 1) % src->ptCount;
	AppendWindingRange( src, start, endIndex, *dst );
}

static bool BridgeBlockedAtPoint( const winding_t *w, const float *normal, const float *prev, const float *point, const float *next )
{
	vec3_t	dir[2];
	vec4_t	planes[2];
	unsigned int	curIdx;
	unsigned int	needed;
	unsigned int	nextIdx;
	unsigned int	prevIdx;
	unsigned int	hits;
	float	d[2];

	Vec3Sub( point, prev, dir[0] );
	Vec3Sub( next, point, dir[1] );
	for ( curIdx = 0; curIdx < 2; curIdx++ )
	{
		Vec3Cross( dir[curIdx], normal, planes[curIdx] );
		Vec3Normalize( planes[curIdx] );
		planes[curIdx][3] = Vec3Dot( point, planes[curIdx] ) + 0.01f;
	}
	needed = (Vec3Dot( planes[0], next ) - planes[0][3] > 0) ? 2 : 1;
	prevIdx = w->ptCount - 2;
	curIdx = w->ptCount - 1;
	for ( nextIdx = 0; nextIdx < w->ptCount; prevIdx = curIdx, curIdx = nextIdx, nextIdx++ )
	{
		if ( !Vec3CompareEpsilon( w->pts[curIdx], point ) )
			continue;
		d[0] = Vec3Dot( w->pts[prevIdx], planes[0] ) - planes[0][3];
		d[1] = Vec3Dot( w->pts[prevIdx], planes[1] ) - planes[1][3];
		hits = (d[0] > 0 ? 1 : 0) + (d[1] > 0 ? 1 : 0);
		if ( hits >= needed )
			return true;
		d[0] = Vec3Dot( w->pts[nextIdx], planes[0] ) - planes[0][3];
		d[1] = Vec3Dot( w->pts[nextIdx], planes[1] ) - planes[1][3];
		hits = (d[0] > 0 ? 1 : 0) + (d[1] > 0 ? 1 : 0);
		if ( hits >= needed )
			return true;
	}
	return false;
}

static void MergeHoleIntoWinding( const winding_t *wInner, const winding_t *wOuter, int innerIndex, int outerIndex, winding_t *w )
{
	int innerPtsNum;
	int outerCount;
	int countInner;
	int isSame;
	int start;
	int end;
	assert( w );
	assert( wInner );
	assert( wOuter );

	assert( w != wInner );
	assert( w != wOuter );
	assert( wInner != wOuter );
	innerPtsNum = wInner->ptCount;
	outerCount = wOuter->ptCount;
	countInner = innerPtsNum;
	isSame = Vec3Compare( wInner->pts[innerIndex], wOuter->pts[outerIndex] );
	if ( isSame ) countInner--;
	w->ptCount = 0;
	start = (innerIndex + 1) % innerPtsNum;
	end = (innerIndex + countInner) % innerPtsNum;
	AppendWindingRange( wInner, start, end, w );
	start = outerIndex;
	end = (outerIndex + outerCount - 1) % outerCount;
	AppendWindingRange( wOuter, start, end, w );
	AppendWindingRange( wOuter, outerIndex, outerIndex, w );
	if ( !isSame ) AppendWindingRange( wInner, innerIndex, innerIndex, w );
}

static bool FindHoleBridge( const float *plane, const winding_t *wInner, const winding_t *wOuter, winding_t *const *holes, int holeCount, int *innerIndex, int *outerIndex, float *bestDistSq )
{
	int		axisX;
	int		axisY;
	int		inner;
	int		outer;
	int		innerPrev;
	int		innerNext;
	int		outerPrev;
	int		outerNext;
	vec3_t	delta;
	float	distSq;
	bool	found;

	assert( plane );
	assert( wInner );
	assert( wOuter );
	assert( wInner != wOuter );
	assert( WindingAreaWithKnownNormal( wOuter, plane ) >= 0 );
	assert( WindingAreaWithKnownNormal( wInner, plane ) <= 0 );

	Vec3ProjectionCoords( plane, &axisX, &axisY );
	found = false;
	for ( inner = 0; inner < wInner->ptCount; inner++ )
	{
		innerPrev = (inner + wInner->ptCount - 1) % wInner->ptCount;
		innerNext = (inner + 1) % wInner->ptCount;
		for ( outer = 0; outer < wOuter->ptCount; outer++ )
		{
			Vec3Sub( wInner->pts[inner], wOuter->pts[outer], delta );
			distSq = Vec3LengthSq( delta );
			if ( distSq >= *bestDistSq )
				continue;
			outerPrev = (outer + wOuter->ptCount - 1) % wOuter->ptCount;
			outerNext = (outer + 1) % wOuter->ptCount;
			if ( EdgeCrossesWinding( wInner, wInner->pts[inner], wOuter->pts[outer], axisX, axisY ) )
				continue;
			if ( EdgeCrossesWinding( wOuter, wInner->pts[inner], wOuter->pts[outer], axisX, axisY ) )
				continue;
			if ( BridgeBlockedAtPoint( wInner, plane, wOuter->pts[outer], wInner->pts[inner], wInner->pts[innerNext] ) )
				continue;
			if ( BridgeBlockedAtPoint( wInner, plane, wInner->pts[innerPrev], wInner->pts[inner], wOuter->pts[outer] ) )
				continue;
			if ( BridgeBlockedAtPoint( wOuter, plane, wOuter->pts[outerPrev], wOuter->pts[outer], wInner->pts[inner] ) )
				continue;
			if ( BridgeBlockedAtPoint( wOuter, plane, wInner->pts[inner], wOuter->pts[outer], wOuter->pts[outerNext] ) )
				continue;
			if ( EdgeCrossesHoles( holes, holeCount, wInner->pts[inner], wOuter->pts[outer], axisX, axisY ) )
				continue;
			*bestDistSq = distSq;
			*innerIndex = inner;
			*outerIndex = outer;
			found = true;
		}
	}
	return found;
}

static bool IsRealTriSurfHole( int ptCount, float area )
{
	float minArea;
	if ( area < 1.0f / 16 ) return false;
	minArea = ptCount * (64.0f + EQUAL_EPSILON);
	if ( area < minArea ) return false;
	return true;
}

static int AddTriSurfHole( winding_t *w, float area, const float *plane, winding_t **holes, float *holeArea, int holeCount, bool debug )
{
	int start0;
	int start1;
	int end0;
	int end1;
	winding_t *subWindings[2];
	float subArea[2];
	int subIndex;
	int holeIndex;
	winding_t *reversed;
	winding_t *visible;
	float visibleArea;
	assert( w );
	assertWithInt( w->ptCount >= 3, w->ptCount );
	assert( area < 0 );
	assert( plane );
	assert( holes );
	assert( holeArea );
	assertWithInt( holeCount >= 0 && holeCount + 1 < MAX_TRISURF_HOLES, holeCount );
	if ( FindWindingPinch( w, &start0, &start1, &end0, &end1 ) )
	{
		if ( start0 == end0 )
		{
			FreeWinding( w );
			return holeCount;
		}
		ExtractWindingArc( w, start1, start0, &subWindings[0] );
		ExtractWindingArc( w, end0, end1, &subWindings[1] );
		FreeWinding( w );
		for ( subIndex = 0; subIndex < 2; subIndex++ )
		{
			subArea[subIndex] = WindingAreaWithKnownNormal( subWindings[subIndex], plane );
			if ( subArea[subIndex] >= 0 ) FreeWinding( subWindings[subIndex] );
			else holeCount = AddTriSurfHole( subWindings[subIndex], subArea[subIndex], plane, holes, holeArea, holeCount, debug );
		}
		return holeCount;
	}
	if ( !IsRealTriSurfHole( w->ptCount, -area ) )
	{
		reversed = ReverseWinding( w );
		if ( !WindingIsConvex( reversed, plane ) ) FreeWinding( reversed );
		else
		{
			visible = ClipWindingHullToOpaqueBrushes( reversed, NULL, plane );
			if ( !visible )
			{
				FreeWinding( w );
				return holeCount;
			}
			if ( visible == reversed ) FreeWinding( visible );
			else
			{
				visibleArea = WindingAreaWithKnownNormal( visible, plane );
				if ( visibleArea == 0 )
				{
					FreeWinding( visible );
					FreeWinding( w );
					return holeCount;
				}
				assertMsg( visibleArea <= -area + EQUAL_EPSILON, "%g, %g", visibleArea, (float)(-area + EQUAL_EPSILON) );
				if ( visibleArea >= -area - EQUAL_EPSILON || IsRealTriSurfHole( visible->ptCount, visibleArea ) )
				{
					FreeWinding( w );
					w = ReverseWinding( visible );
					FreeWinding( visible );
					area = -visibleArea;
				}
				else FreeWinding( visible );
			}
		}
	}
	for ( holeIndex = holeCount; holeIndex > 0 && holeArea[holeIndex - 1] < -area; holeIndex-- )
	{
		holes[holeIndex] = holes[holeIndex - 1];
		holeArea[holeIndex] = holeArea[holeIndex - 1];
	}
	holes[holeIndex] = w;
	holeArea[holeIndex] = -area;
	return holeCount + 1;
}

static int SplitWindingHoles( winding_t **w, const float *plane, winding_t **holes, float *holeArea, bool debug )
{
	int start0;
	int start1;
	int end0;
	int end1;
	int holeCount;
	winding_t *subWindings[2];
	float subArea[2];
	int outerIndex;
	int innerIndex;
	holeCount = 0;
	while ( FindWindingPinch( *w, &start0, &start1, &end0, &end1 ) )
	{
		if ( start0 == end0 ) return -1;
		if ( start1 == end0 )
		{
			assert( start0 == end1 );
			end0 = start0;
			end1 = start1;
			assert( start1 != start0 );
		}
		else
		{
			assert( start0 != end1 );
		}
		ExtractWindingArc( *w, start1, start0, &subWindings[0] );
		ExtractWindingArc( *w, end0, end1, &subWindings[1] );
		subArea[0] = WindingAreaWithKnownNormal( subWindings[0], plane );
		subArea[1] = WindingAreaWithKnownNormal( subWindings[1], plane );
		if ( (subArea[0] >= 0 && subArea[1] >= 0) || start0 == end0 )
		{
			outerIndex = subArea[1] > subArea[0];
			innerIndex = 1 - outerIndex;
			FreeWinding( subWindings[innerIndex] );
		}
		else
		{
			vsanityCheck( subArea[0] >= 0 || subArea[1] >= 0, "%s", va( "%g, %g", subArea[0], subArea[1] ) );
			if ( subArea[0] < 0 )
			{
				innerIndex = 0;
				outerIndex = 1;
			}
			else
			{
				innerIndex = 1;
				outerIndex = 0;
			}
			sanityCheckFloatGt( subArea[outerIndex], -subArea[innerIndex] );
			holeCount = AddTriSurfHole( subWindings[innerIndex], subArea[innerIndex], plane, holes, holeArea, holeCount, debug );
		}
		FreeWinding( *w );
		*w = subWindings[outerIndex];
	}
	return holeCount;
}

static void FindTriSurfHoles( triSurf_t *surf, bool debug )
{
	winding_t *holes[MAX_TRISURF_HOLES];
	float holeArea[MAX_TRISURF_HOLES];
	winding_t *w;
	surf->holeCount = 0;
	surf->holes = NULL;
	if ( surf->w->ptCount <= 8 ) return;
	w = CopyWinding( surf->w );
	surf->holeCount = SplitWindingHoles( &w, surf->props->plane, holes, holeArea, debug );
	assertWithInt( surf->holeCount >= 0, surf->holeCount );
	if ( surf->holeCount )
	{
		surf->holes = new winding_t *[surf->holeCount];
		memcpy( surf->holes, holes, surf->holeCount * sizeof( holes[0] ) );
	}
	FreeWinding( surf->w );
	surf->w = w;
}

static int FindOccludedWindingNotch( const winding_t *w, int begin, const vec3_t normal )
{
	int firstNum;
	int lastNum;
	int prev;
	int end;
	int notchLength;
	winding_t *notch;
	int ptIndex;
	firstNum = (begin + 1) % w->ptCount;
	lastNum = firstNum;
	prev = begin;
	notchLength = 0;
	for ( ; ; )
	{
		end = (lastNum + 1) % w->ptCount;
		assert( end != begin );
		if ( WindingCornerIsConcave( w, end, lastNum, prev, normal ) ) break;
		if ( WindingCornerIsConcave( w, begin, end, lastNum, normal ) ) break;
		if ( WindingCornerIsConcave( w, firstNum, begin, end, normal ) ) break;
		prev = lastNum;
		lastNum = end;
		notchLength++;
	}
	while ( notchLength )
	{
		notch = AllocWinding( notchLength + 2 );
		notch->ptCount = notchLength + 2;
		for ( ptIndex = 0; ptIndex < notch->ptCount; ptIndex++ )
			Vec3Copy( w->pts[(begin + notch->ptCount - ptIndex - 1) % w->ptCount], notch->pts[ptIndex] );
		assert( WindingIsConvex( notch, normal ) );
		if ( !WindingHasUnoccludedFragment( notch ) ) break;
		notchLength--;
	}
	return notchLength;
}

static bool EdgeIsClearOfTriSurf( const triSurf_t *surf, const float *p0, const float *p1, int axisX, int axisY )
{
	if ( EdgeCrossesWinding( surf->w, p0, p1, axisX, axisY ) ) return false;
	if ( EdgeCrossesHoles( surf->holes, surf->holeCount, p0, p1, axisX, axisY ) ) return false;
	return true;
}

static bool TryCloseWindingNotch( triSurf_t *surf, int begin, int end, const vec4_t plane, int axisX, int axisY )
{
	winding_t *w;
	winding_t *notch;
	int i0;
	int i1;
	int j0;
	int j1;
	vec3_t dirA;
	vec3_t dirB;
	vec3_t edge;
	float dotAA;
	float dotAB;
	float dotBB;
	float determinant;
	float eDotA;
	float eDotB;
	float s;
	float t;
	vec3_t ptA;
	vec3_t ptB;
	vec3_t mid;
	float distToPlane;
	float area;
	// Intersect the lines through edges (i0,i1) and (j0,j1) in a least-squares
	// sense; dirA and dirB are the direction vectors of those edges.
	w = surf->w;
	i0 =(begin + w->ptCount - 1) % w->ptCount;
	i1 = begin;
	j0 = end % w->ptCount;
	j1 = (end + 1) % w->ptCount;
	if ( j1 == i0 ) return false;
	assert( i0 != j0 && i1 != j0 && i1 != j1 );
	Vec3Sub( w->pts[i1], w->pts[i0], dirA );
	Vec3Sub( w->pts[j1], w->pts[j0], dirB );
	dotAA = Vec3Dot( dirA, dirA );
	dotAB = Vec3Dot( dirA, dirB );
	dotBB = Vec3Dot( dirB, dirB );
	determinant = dotAA * dotBB - dotAB * dotAB;
	if ( determinant <= 1.0f ) return false;
	Vec3Sub( w->pts[j0], w->pts[i1], edge );
	eDotA = Vec3Dot( dirA, edge );
	eDotB = Vec3Dot( dirB, edge );
	s = (eDotA * dotBB - eDotB * dotAB) / determinant;
	if ( s <= EQUAL_EPSILON ) return false;
	t = (eDotB * dotAA - eDotA * dotAB) / determinant;
	if ( t <= EQUAL_EPSILON ) return false;
	Vec3Mad( w->pts[i1], s, dirA, ptA );
	Vec3Mad( w->pts[j0], -t, dirB, ptB );
	Vec3Avg( ptA, ptB, mid );
	distToPlane = Vec3Dot( mid, plane ) - plane[3];
	Vec3Mad( mid, -distToPlane, plane, mid );
	notch = AllocWinding( 3 );
	notch->ptCount = 3;
	Vec3Copy( mid, notch->pts[0] );
	Vec3Copy( w->pts[j0], notch->pts[1] );
	Vec3Copy( w->pts[i1], notch->pts[2] );
	area = WindingAreaWithKnownNormal( notch, plane );
	if ( area < EQUAL_EPSILON || WindingMinimumWidth( notch, plane ) > 8.0f + EQUAL_EPSILON )
	{
		FreeWinding( notch );
		return false;
	}
	if ( WindingHasUnoccludedFragment( notch ) ) return false;
	if ( !EdgeIsClearOfTriSurf( surf, mid, w->pts[i1], axisX, axisY ) ) return false;
	if ( !EdgeIsClearOfTriSurf( surf, mid, w->pts[j0], axisX, axisY ) ) return false;
	Vec3Copy( mid, surf->w->pts[begin] );
	return true;
}

static bool RemoveTriSurfNotches( triSurf_t *surf, bool debug )
{
	int axisX;
	int axisY;
	int begin;
	int start;
	int end;
	int notchLen;
	bool changed;
	if ( surf->w->ptCount <= 4 ) return false;
	Vec3ProjectionCoords( surf->props->plane, &axisX, &axisY );
	changed = false;
	for ( begin = 0; begin < surf->w->ptCount; )
	{
		notchLen = FindOccludedWindingNotch( surf->w, begin, surf->props->plane );
		if ( !notchLen )
		{
			begin++;
			continue;
		}
		start = begin + 1;
		end = start + notchLen;
		if ( TryCloseWindingNotch( surf, begin, end, surf->props->plane, axisX, axisY ) )
		{
			end++;
			notchLen++;
		}
		if ( end > surf->w->ptCount )
			memmove( surf->w->pts[0], surf->w->pts[end - surf->w->ptCount], (surf->w->ptCount - notchLen) * sizeof( surf->w->pts[0] ) );
		else
			memmove( surf->w->pts[start], surf->w->pts[end], (surf->w->ptCount - end) * sizeof( surf->w->pts[0] ) );
		surf->w->ptCount -= notchLen;
		changed = true;
		begin = 0;
	}
	return changed;
}

void TetherTriSurfHoles( triSurf_t *surf, bool isSelected )
{
	int			originalPointCount;
	int			holeIndex;
	int			chosenHoleIndex;
	int			innerIndex;
	int			outerIndex;
	float		bestDistSq;
	winding_t	*w;
	winding_t	*baseWinding;

	if ( !surf->holeCount )
		return;
	originalPointCount = surf->w->ptCount;
	for ( holeIndex = 0; holeIndex < surf->holeCount; holeIndex++ )
		originalPointCount += surf->holes[holeIndex]->ptCount + 2;
	w = AllocWinding( originalPointCount );
	sanityCheck( w->ptCount == 0 );

	//
	// Each pass picks the hole vertex that can be joined to the outer winding by
	// the shortest bridge edge that crosses no winding edge and no other hole,
	// then splices that hole into the outer winding along the bridge:
	//
	//   outer:  ... o[j-1] o[j] o[j+1] ...
	//   hole:   ... h[i-1] h[i] h[i+1] ...
	//   merged: h[i+1] ... h[i-1] h[i] o[j] o[j+1] ... o[j-1] o[j] h[i]
	//
	// The bridge is walked once in each direction, so the merged winding covers
	// the same area without the hole.  The merged winding becomes the outer
	// winding of the next pass, until no holes are left.
	//
	// A hole vertex that coincides with its outer vertex is not repeated, so
	// such a splice adds one point less than the two bridge points reserved
	// per hole in originalPointCount; w is allocated once for the worst
	// case and reused by every pass.
	//

	baseWinding = surf->w;
	while ( surf->holeCount )
	{
		innerIndex = 0;
		outerIndex = 0;
		bestDistSq = FLT_MAX;
		chosenHoleIndex = -1;
		for ( holeIndex = 0; holeIndex < surf->holeCount; holeIndex++ )
		{
			assert( originalPointCount >= surf->holes[holeIndex]->ptCount + baseWinding->ptCount + 2 );
			if ( FindHoleBridge( surf->props->plane, surf->holes[holeIndex], baseWinding, surf->holes, surf->holeCount, &innerIndex, &outerIndex, &bestDistSq ) )
				chosenHoleIndex = holeIndex;
		}
		assert( chosenHoleIndex >= 0 );
		MergeHoleIntoWinding( surf->holes[chosenHoleIndex], baseWinding, innerIndex, outerIndex, w );
		FreeWinding( baseWinding );
		FreeWinding( surf->holes[chosenHoleIndex] );
		surf->holeCount--;
		surf->holes[chosenHoleIndex] = surf->holes[surf->holeCount];
		if ( surf->holeCount )
		{
			baseWinding = CopyWinding( w );
		}
	}
	delete[] surf->holes;
	surf->holes = NULL;
	surf->w = w;
}

// Integer windings hold indices into the current merged vertex map.
int RemoveWindingSpikes( int ptCount, int *indices )
{
	int i;
	int im1;
	int im2;
restart:
	im2 = ptCount - 2;
	im1 = ptCount - 1;
	i = 0;
	while ( i < ptCount )
	{
		if ( indices[im2] != indices[i] )
		{
			im2 = im1;
			im1 = i;
			i++;
			continue;
		}
		ptCount -= 2;
		if ( ptCount < 3 ) return 0;
		if ( im1 == ptCount )
		{
		}
		else if ( im2 == ptCount )
		{
		}
		else if ( !im1 ) memmove( indices, indices + 2, ptCount * sizeof( indices[0] ) );
		else
		{
			assert( ptCount + 2 - i > 0 );
			assert( im2 < i );
			memmove( &indices[im2], &indices[i], (ptCount - im2) * sizeof( indices[0] ) );
		}
		goto restart;
	}
	return ptCount;
}

intWinding_t *AllocIntWinding( int ptCount )
{
	intWinding_t *w;
	int size;
	assertWithInt( ptCount > 0, ptCount );
	size = offsetof( intWinding_t, pts ) + ptCount * sizeof( w->pts[0] );
	w = (intWinding_t *)new byte[size];
	if ( !w ) Error( "Out of memory on %i-point integer winding", ptCount );
	memset( w, 0, size );
	return w;
}

void FreeIntWinding( intWinding_t *w )
{
	assert( w );
	delete[] (byte *)w;
}

intWinding_t *CopyIntWinding( const intWinding_t *w )
{
	intWinding_t *copy;
	int size;
	assert( w );
	copy = AllocIntWinding( w->ptCount );
	size = offsetof( intWinding_t, pts ) + w->ptCount * sizeof( w->pts[0] );
	memcpy( copy, w, size );
	return copy;
}

const float *GetMergedVert( int index )
{
	bcassert( index, mergeGlob.vertCount );
	return mergeGlob.vertMap[index];
}

static winding_t *IntWindingToWinding( const intWinding_t *intWinding )
{
	winding_t *w;
	int ptIndex;
	assert( intWinding );
	w = AllocWinding( intWinding->ptCount );
	w->ptCount = intWinding->ptCount;
	for ( ptIndex = 0; ptIndex < intWinding->ptCount; ptIndex++ )
		Vec3Copy( mergeGlob.vertMap[intWinding->pts[ptIndex]], w->pts[ptIndex] );
	return w;
}

static int AddVertToMap( const vec3_t xyz )
{
	int		vertIndex;

	for ( vertIndex = 0; vertIndex < mergeGlob.vertCount; vertIndex++ )
	{
		if ( Vec3CompareCustomEpsilon( xyz, mergeGlob.vertMap[vertIndex], 0.1f ) )
			return vertIndex;
	}
	Vec3Copy( xyz, mergeGlob.vertMap[vertIndex] );
	mergeGlob.vertCount++;
	return vertIndex;
}

static intWinding_t *IntWindingFromWinding( const winding_t *w )
{
	int indices[1024];
	int ptIndex;
	unsigned int indexCount;
	intWinding_t *intWinding;
	assert( w->ptCount <= ARRAY_COUNT( indices ) );
	indexCount = 0;
	for ( ptIndex = 0; ptIndex < w->ptCount; ptIndex++ )
	{
		indices[indexCount] = AddVertToMap( w->pts[ptIndex] );
		if ( !indexCount || indices[indexCount] != indices[indexCount - 1] ) indexCount++;
	}
	while ( indexCount && indices[indexCount - 1] == indices[0] ) indexCount--;
	if ( indexCount >= 3 ) indexCount = RemoveWindingSpikes( indexCount, indices );
	if ( indexCount >= 3 )
	{
		intWinding = AllocIntWinding( indexCount );
		intWinding->ptCount = indexCount;
		memcpy( intWinding->pts, indices, indexCount * sizeof( indices[0] ) );
	}
	else intWinding = NULL;
	return intWinding;
}

static void BuildIntWindings( intWinding_t **windings, int extraVertCount )
{
	int		surfIndex;
	int		vertCount;

	assert( mergeGlob.vertMap == NULL );
	assert( mergeGlob.vertCount == 0 );
	vertCount = extraVertCount;
	for ( surfIndex = 0; surfIndex < mergeGlob.surfCount; surfIndex++ )
		vertCount += mergeGlob.surfs[surfIndex]->w->ptCount;
	mergeGlob.vertMap = new vec3_t[vertCount];
	mergeGlob.vertCount = 0;
	for ( surfIndex = 0; surfIndex < mergeGlob.surfCount; )
	{
		windings[surfIndex] = IntWindingFromWinding( mergeGlob.surfs[surfIndex]->w );
		FreeWinding( mergeGlob.surfs[surfIndex]->w );
		mergeGlob.surfs[surfIndex]->w = NULL;
		if ( windings[surfIndex] )
		{
			surfIndex++;
		}
		else
		{
			mergeGlob.surfCount--;
			FreeTriSurf( mergeGlob.surfs[surfIndex] );
			memmove( &mergeGlob.surfs[surfIndex], &mergeGlob.surfs[surfIndex + 1], (mergeGlob.surfCount - surfIndex) * sizeof( mergeGlob.surfs[0] ) );
		}
	}
}

static void FreeVertMap( void )
{
	assert( mergeGlob.vertMap );
	delete[] mergeGlob.vertMap;
	mergeGlob.vertMap = NULL;
	mergeGlob.vertCount = 0;
}

static bool CanRemoveWindingPoint( const winding_t *w, int start, int middle, int end, int axisX, int axisY )
{
	int prevIdx;
	int curIdx;
	for ( prevIdx = (end + 1) % w->ptCount, curIdx = (end + 2) % w->ptCount; curIdx != start; prevIdx = curIdx, curIdx = (curIdx + 1) % w->ptCount )
	{
		if ( SegmentsCross2D( w->pts[start], w->pts[end], w->pts[prevIdx], w->pts[curIdx], axisX, axisY ) ) return false;
	}
	return true;
}

static void RemoveCollinearWindingPoints( winding_t *w, int axisX, int axisY, float epsilon )
{
	int prev;
	int cur;
	int next;
	assert( w );
	for ( prev = 0; prev < w->ptCount; )
	{
		cur = (prev + 1) % w->ptCount;
		next = (prev + 2) % w->ptCount;
		if ( (ColinearEdge( w->pts[prev], w->pts[cur], w->pts[next], epsilon ) || Vec3CompareCustomEpsilon( w->pts[cur], w->pts[next], epsilon ))
			&& CanRemoveWindingPoint( w, prev, cur, next, axisX, axisY ) )
		{
			w->ptCount--;
			if ( next ) memmove( w->pts[cur], w->pts[next], (w->ptCount - cur) * sizeof( w->pts[0] ) );
			continue;
		}
		prev++;
	}
}

bool SimplifyMergedTriSurf( triSurf_t *surf, float epsilon )
{
	int		axisX;
	int		axisY;
	int		holeIndex;

	Vec3ProjectionCoords( surf->props->plane, &axisX, &axisY );
	RemoveCollinearWindingPoints( surf->w, axisX, axisY, epsilon );
	if ( surf->w->ptCount < 3 )
		return false;
	for ( holeIndex = 0; holeIndex < surf->holeCount; )
	{
		RemoveCollinearWindingPoints( surf->holes[holeIndex], axisX, axisY, epsilon );
		if ( surf->holes[holeIndex]->ptCount >= 3 )
		{
			float area = WindingAreaWithKnownNormal( surf->holes[holeIndex], surf->props->plane );
			if ( area < 0 )
			{
				holeIndex++;
				continue;
			}
		}
		FreeWinding( surf->holes[holeIndex] );
		surf->holeCount--;
		if ( !surf->holeCount )
		{
			delete[] surf->holes;
			surf->holes = NULL;
			break;
		}
		surf->holes[holeIndex] = surf->holes[surf->holeCount];
	}
	return true;
}

static int AddWindingWithoutOverlap_r( int start, int surfCount, int prevSurfCount, winding_t *in, triSurfProps_t *props )
{
	// Valid coordinate range, widened slightly, for the overlap check below.
	static const float errorCheckMin = MIN_WORLD_COORD - 0.1f;
	static const float errorCheckMax = MAX_WORLD_COORD + 0.1f;
	winding_t		*clipWinding;
	winding_t		*front;
	winding_t		*back;
	int				surfIndex;
	int				ptIndex;
	winding_t		*other;
	const float		*plane;
	vec3_t			edge;
	vec3_t			edgeNormal;
	float			dist;

	assert( errorCheckMin < MIN_WORLD_COORD );
	assert( errorCheckMax > MAX_WORLD_COORD );
	clipWinding = in;
	for ( surfIndex = start; surfIndex < prevSurfCount; surfIndex++ )
	{
		other = mergeGlob.surfs[surfIndex]->w;
		plane = mergeGlob.surfs[surfIndex]->props->plane;
		if ( CoplanarWindingsDisjoint( other, clipWinding, plane, 0.1f ) )
			continue;
		for ( ptIndex = 0; ptIndex < other->ptCount; ptIndex++ )
		{
			Vec3Sub( other->pts[(ptIndex + 1) % other->ptCount], other->pts[ptIndex], edge );
			Vec3Cross( plane, edge, edgeNormal );
			Vec3Normalize( edgeNormal );
			dist = Vec3Dot( edgeNormal, other->pts[ptIndex] );
			ClipTriWindingEpsilon( clipWinding, other, edgeNormal, dist, 0.1f, &front, &back );
			if ( back )
			{
				if ( front )
					surfCount = AddWindingWithoutOverlap_r( start + 1, surfCount, prevSurfCount, front, props );
				FreeWinding( clipWinding );
				clipWinding = back;
				if ( ptIndex + 1 == other->ptCount )
				{
					FreeWinding( clipWinding );
					return surfCount;
				}
			}
			else if ( front )
			{
				FreeWinding( clipWinding );
				clipWinding = front;
				break;
			}
			else
			{
				Error( "code bug: AddWindingWithoutOverlap_r: winding disappeared\n" );
			}
		}
	}

	if ( surfCount == MAX_WINDINGS_PER_CONCAVE_GROUP )
		Error( "MAX_WINDINGS_PER_CONCAVE_GROUP (%i) exceeded\nTry -blocksize 0.\n", MAX_WINDINGS_PER_CONCAVE_GROUP );
	assertMsg( surfCount >= prevSurfCount, "%i, %i", surfCount, prevSurfCount );
	assertMsg( surfCount <= mergeGlob.surfCount, "%i, %i", surfCount, mergeGlob.surfCount );
	if ( surfCount != prevSurfCount )
	{
		mergeGlob.surfs[mergeGlob.surfCount] = mergeGlob.surfs[surfCount];
		mergeGlob.surfs[surfCount] = AllocTriSurf( clipWinding, props );
		mergeGlob.surfCount++;
	}

	mergeGlob.surfs[surfCount]->w = clipWinding;
	sanityCheck( mergeGlob.surfs[surfCount]->props == props );
	return surfCount + 1;
}

static int CompareTriSurfsForMerge( const void *elem0, const void *elem1 )
{
	const triSurf_t	*surf0;
	const triSurf_t	*surf1;
	int				axisX;
	int				axisY;

	surf0 = *(const triSurf_t **)elem0;
	surf1 = *(const triSurf_t **)elem1;
	Vec3ProjectionCoords( surf0->props->plane, &axisX, &axisY );
	if ( surf0->mins[axisX] < surf1->mins[axisX] )
		return -1;
	else if ( surf0->mins[axisX] > surf1->mins[axisX] )
		return 1;
	if ( surf0->mins[axisY] < surf1->mins[axisY] )
		return -1;
	else if ( surf0->mins[axisY] > surf1->mins[axisY] )
		return 1;
	return 0;
}

static void RemoveOverlappingMergeSurfs( int holeMode, bool keepFragments )
{
	int		start;
	int		surfIndex;
	int		nextIndex;

	if ( !holeMode )
		return;
	if ( holeMode == 2 )
		start = 1;
	else
		start = 0;
	triSurf_t *surf;
	for ( surfIndex = start; surfIndex < mergeGlob.surfCount; surfIndex = nextIndex )
	{
		surf = mergeGlob.surfs[surfIndex];
		nextIndex = AddWindingWithoutOverlap_r( start, surfIndex, surfIndex, surf->w, surf->props );
		if ( surfIndex == nextIndex )
		{
			mergeGlob.surfs[surfIndex]->w = NULL;
			FreeTriSurf( mergeGlob.surfs[surfIndex] );
			mergeGlob.surfCount--;
			mergeGlob.surfs[surfIndex] = mergeGlob.surfs[mergeGlob.surfCount];
		}
	}
}

int FindSharedIntWindingRun( const intWinding_t *w0, const intWinding_t *w1, int *start0, int *start1 )
{
	int		maxDupCount;
	int		i0;
	int		i1;
	int		prev0;
	int		next1;
	int		next0;
	int		prev1;
	int		runLen;

	maxDupCount = I_min( w0->ptCount, w1->ptCount );
	for ( i0 = 0; i0 < w0->ptCount; i0++ )
	{
		for ( i1 = 0; i1 < w1->ptCount; i1++ )
		{
			if ( w0->pts[i0] != w1->pts[i1] )
				continue;
			runLen = 1;
			if ( !i0 )
			{
				do
				{
					prev0 = (i0 + w0->ptCount - runLen) % w0->ptCount;
					next1 = (i1 + runLen) % w1->ptCount;
					if ( w0->pts[prev0] != w1->pts[next1] )
						break;
					runLen++;
				} while ( runLen < maxDupCount );
				if ( runLen > 1 )
				{
					i0 = prev0;
					i1 = next1;
					if ( runLen < maxDupCount )
					{
						i0++;
						if ( !i1 )
							i1 = w1->ptCount;
						i1--;
					}
				}
			}
			while ( runLen < maxDupCount )
			{
				next0 = (i0 + runLen) % w0->ptCount;
				prev1 = (i1 + w1->ptCount - runLen) % w1->ptCount;
				if ( w0->pts[next0] != w1->pts[prev1] )
					break;
				runLen++;
			}
			if ( runLen == 1 )
				continue;
			*start0 = i0;
			*start1 = i1;
			return runLen;
		}
	}
	return 0;
}

void RemoveIntWindingRun( intWinding_t *w0, int start, int dupCount )
{
	bool	isOpen;
	int		end;
	int		prev;
	int		next;

	isOpen = false;
	if ( w0->pts[start] != w0->pts[(start + dupCount) % w0->ptCount] )
	{
		isOpen = true;
		start++;
		if ( start == w0->ptCount )
			start = 0;
		dupCount -= 2;
	}
	vassert( w0->ptCount - dupCount >= 3 || w0->ptCount == dupCount, "%s", va( "%i, %i", w0->ptCount, dupCount ) );
	if ( w0->ptCount == dupCount )
		return;

	// remove the run
	end = start + dupCount;
	if ( end != w0->ptCount )
	{
		if ( end > w0->ptCount )
		{
			end -= w0->ptCount;
			start = 0;
		}
		memmove( &w0->pts[start], &w0->pts[end], (w0->ptCount - end) * sizeof( w0->pts[0] ) );
	}
	w0->ptCount -= dupCount;

	// an open run keeps its end points, so no spike can appear at the seam
	if ( isOpen )
		return;

	// the run was closed on both ends: the points on either side of the gap may
	// now be the same point, so keep removing the resulting two-point spikes
	// until the seam is clean

	for ( ; ; )
	{
		prev = (start + w0->ptCount - 1) % w0->ptCount;
		next = (start + 1) % w0->ptCount;
		if ( w0->pts[prev] != w0->pts[next] )
			break;
		w0->ptCount -= 2;

		if ( !next )
		{
			// the spike wrapped around the end of the winding
			start = next;
		}
		else if ( start == w0->ptCount )
		{
			// the spike was the last two points
			start = prev;
		}
		else
		{
			memmove( &w0->pts[start], &w0->pts[start + 2], (w0->ptCount - start) * sizeof( w0->pts[0] ) );

			if ( start < prev )
				start = prev - 2;
			else
				start = prev;
		}

		assert( w0->ptCount >= 3 );
	}
}

intWinding_t *MergeIntWindings( intWinding_t *w0, intWinding_t *w1, int surfIndex0, int surfIndex1, int start0, int start1, int dupCount )
{
	intWinding_t	*w;
	int				i;

	w = AllocIntWinding( w0->ptCount + w1->ptCount - 2 * (dupCount - 1) );
	w->ptCount = 0;
	sanityCheck( dupCount > 1 );
	sanityCheck( w0->ptCount > 1 );

	for ( i = dupCount - 1; i < w0->ptCount; i++ )
	{
		int firstPt = (start0 + i) % w0->ptCount;
		w->pts[w->ptCount] = w0->pts[firstPt];
		w->ptCount++;
	}
	sanityCheck( w->ptCount );
	for ( i = 0; i <= w1->ptCount - dupCount; i++ )
	{
		int skipPt = (start1 + i) % w1->ptCount;
		if ( w1->pts[skipPt] != w->pts[w->ptCount - 1] )
			break;
	}
	for ( ; i <= w1->ptCount - dupCount; i++ )
	{
		int nextPt = (start1 + i) % w1->ptCount;
		w->pts[w->ptCount] = w1->pts[nextPt];
		w->ptCount++;
	}
	while ( w->pts[w->ptCount - 1] == w->pts[0] )
		w->ptCount--;
	return w;
}

int MergeTriSurfGroup( int holeMode, triSurf_t *baseSurf, int (*mergeCallback)( triSurf_t **surfs, intWinding_t **windings, int surfCount, triSurf_t *baseSurf, intWinding_t *baseWinding, bool keepFragments ), bool keepFragments )
{
	intWinding_t	*windings[MAX_WINDINGS_PER_CONCAVE_GROUP];
	intWinding_t	*baseWinding;
	int				surfIndex;

	assertWithInt( mergeGlob.surfCount >= 1, mergeGlob.surfCount );
	RemoveOverlappingMergeSurfs( holeMode, keepFragments );
	if ( mergeGlob.surfCount == 1 && !baseSurf )
		return 1;
	if ( holeMode == 2 )
		qsort( mergeGlob.surfs + 1, mergeGlob.surfCount - 1, sizeof( mergeGlob.surfs[0] ), CompareTriSurfsForMerge );
	else
		qsort( mergeGlob.surfs, mergeGlob.surfCount, sizeof( mergeGlob.surfs[0] ), CompareTriSurfsForMerge );
	FixTJunctions( mergeGlob.surfs, mergeGlob.surfCount, baseSurf );
	BuildIntWindings( windings, baseSurf ? baseSurf->w->ptCount : 0 );
	if ( baseSurf )
		baseWinding = IntWindingFromWinding( baseSurf->w );
	else
		baseWinding = NULL;
	if ( !baseSurf || baseWinding )
		mergeGlob.surfCount = mergeCallback( mergeGlob.surfs, windings, mergeGlob.surfCount, baseSurf, baseWinding, keepFragments );
	for ( surfIndex = 0; surfIndex < mergeGlob.surfCount; surfIndex++ )
	{
		mergeGlob.surfs[surfIndex]->w = IntWindingToWinding( windings[surfIndex] );
		FreeIntWinding( windings[surfIndex] );
	}
	if ( baseSurf && baseWinding )
	{
		baseSurf->w = IntWindingToWinding( baseWinding );
		FreeIntWinding( baseWinding );
	}
	FreeVertMap();
	return mergeGlob.surfCount;
}

void ClearMergeSurfs( void )
{
	mergeGlob.surfCount = 0;
}

bool HaveMergeSurfs( void )
{
	return mergeGlob.surfCount > 0;
}

void PushMergeSurfFront( triSurf_t *surf, triSurf_t **listHead )
{
	assert( surf );
	if ( mergeGlob.surfCount == mergeGlob.surfLimit )
		Error( "more than %i windings\n", mergeGlob.surfLimit );
	UnlinkTriSurf( surf, listHead );
	mergeGlob.surfs[mergeGlob.surfCount] = mergeGlob.surfs[0];
	mergeGlob.surfs[0] = surf;
	mergeGlob.surfCount++;
}

void AddMergeSurf( triSurf_t *surf, triSurf_t **listHead )
{
	assert( surf );
	if ( mergeGlob.surfCount == mergeGlob.surfLimit )
		Error( "more than %i windings\n", mergeGlob.surfLimit );
	UnlinkTriSurf( surf, listHead );
	mergeGlob.surfs[mergeGlob.surfCount] = surf;
	mergeGlob.surfCount++;
}

int GetMergeSurfCount( void )
{
	return mergeGlob.surfCount;
}

void PopMergeSurfs( int mark )
{
	assertMsg( mark <= mergeGlob.surfCount, "%i, %i", mark, mergeGlob.surfCount );
	while ( mergeGlob.surfCount > mark )
	{
		mergeGlob.surfCount--;
		FreeTriSurf( mergeGlob.surfs[mergeGlob.surfCount] );
	}
}

static void AddGroupableMergeSurf( triSurf_t *surf )
{
	assert( GetTrisTransientMode() == TRIS_TRANSIENT_MERGE_CHECK_COUNT );
	if ( surf->transient.checkCount == mergeGlob.checkCount )
		return;
	surf->transient.checkCount = mergeGlob.checkCount;
	if ( !mergeGlob.GroupableCallback( mergeGlob.surfs[0], surf ) )
		return;
	AddMergeSurf( surf, mergeGlob.listHead );
}

static void CollectMergeGroup( triSurf_t *surf )
{
	int		surfIndex;

	assert( mergeGlob.GroupableCallback );
	assert( mergeGlob.surfs );

	mergeGlob.checkCount++;
	mergeGlob.surfs[0] = surf;
	mergeGlob.surfCount = 1;
	UnlinkTriSurf( surf, mergeGlob.listHead );

	for ( surfIndex = 0; surfIndex < mergeGlob.surfCount; surfIndex++ )
	{
		mergeGlob.checkSurf = mergeGlob.surfs[surfIndex];
		sanityCheck( mergeGlob.checkSurf );
		ForEachTriSurfInBounds( mergeGlob.checkSurf->mins, mergeGlob.checkSurf->maxs, AddGroupableMergeSurf );
	}
}

static void AddGroupableMergeSurfCopy( triSurf_t *surf )
{
	assert( GetTrisTransientMode() == TRIS_TRANSIENT_MERGE_CHECK_COUNT );
	if ( surf->transient.checkCount == mergeGlob.checkCount )
		return;
	surf->transient.checkCount = mergeGlob.checkCount;
	if ( !mergeGlob.GroupableCallback( mergeGlob.checkSurf, surf ) )
		return;
	if ( mergeGlob.surfCount == mergeGlob.surfLimit )
		Error( "more than %i windings\n", mergeGlob.surfLimit );
	mergeGlob.surfs[mergeGlob.surfCount] = CopyTriSurf( surf );
	mergeGlob.surfCount++;
}

static void CollectMergeGroupCopies( triSurf_t *surf )
{
	int surfIndex;
	assert( mergeGlob.GroupableCallback );
	assert( mergeGlob.surfs );
	mergeGlob.checkCount++;
	mergeGlob.checkSurf = surf;
	mergeGlob.surfCount = 0;
	for ( surfIndex = -1; ; )
	{
		sanityCheck( mergeGlob.checkSurf );
		ForEachTriSurfInBounds( mergeGlob.checkSurf->mins, mergeGlob.checkSurf->maxs, AddGroupableMergeSurfCopy );
		if ( ++surfIndex == mergeGlob.surfCount ) break;
		mergeGlob.checkSurf = mergeGlob.surfs[surfIndex];
	}
}

void BuildMergeGridTree( triSurf_t *list, const vec3_t mins, const vec3_t maxs )
{
	triSurf_t	*surf;

	BuildGridTree( mins, maxs );
	for ( surf = list; surf; surf = surf->visGroupNext )
	{
		WindingBounds( surf->w, surf->mins, surf->maxs );
		Vec3Sub( surf->mins, epsilonVec, surf->mins );
		Vec3Add( surf->maxs, epsilonVec, surf->maxs );
		LinkTriSurfIntoGridTree( surf );
	}
	SetTJuncEpsilon( 0.1f );
	SetTJuncUseGrid( false );
}

void MergeTriSurfListIntoConcave( triSurf_t **visGroupList, const vec3_t mins, const vec3_t maxs, int (*mergeCallback)( triSurf_t **surfs, intWinding_t **windings, int surfCount, triSurf_t *baseSurf, intWinding_t *baseWinding, bool dirty ) )
{
	triSurf_t *mergedList;
	triSurf_t *groupHead;
	triSurf_t *mergeSurf;
	int surfIndex;
	bool dirty;
	assert( visGroupList );
	if ( !*visGroupList ) return;
	BuildMergeGridTree( *visGroupList, mins, maxs );
	dirty = false;
	mergeGlob.listHead = visGroupList;
	mergedList = NULL;
	for ( groupHead = *mergeGlob.listHead; groupHead; groupHead = *mergeGlob.listHead )
	{
		CollectMergeGroup( groupHead );
		MergeTriSurfGroup( mergeGlob.holeMode, NULL, mergeCallback, dirty );
		for ( surfIndex = 0; surfIndex < mergeGlob.surfCount; surfIndex++ )
		{
			mergeSurf = mergeGlob.surfs[surfIndex];
			// debug watch pointer
			FindTriSurfHoles( mergeSurf, mergeSurf == (triSurf_t *)0x3c6159e8 );
			if ( !SimplifyMergedTriSurf( mergeSurf, 0.1f ) )
			{
				FreeTriSurf( mergeSurf );
				continue;
			}
			if ( RemoveTriSurfNotches( mergeSurf, mergeSurf == (triSurf_t *)0x3c6159e8 ) && !SimplifyMergedTriSurf( mergeSurf, 0.1f ) )
			{
				FreeTriSurf( mergeSurf );
				continue;
			}
			mergeSurf->visGroupNext = mergedList;
			mergeSurf->visGroupPrev = NULL;
			if ( mergeSurf->visGroupNext ) mergeSurf->visGroupNext->visGroupPrev = mergeSurf;
			mergedList = mergeSurf;
			sanityCheckWithInt( mergeSurf->holeCount >= 0 && mergeSurf->holeCount <= MAX_TRISURF_HOLES, mergeSurf->holeCount );
			sanityCheckWithInt( (mergeSurf->holeCount == 0) == (mergeSurf->holes == 0), mergeSurf->holeCount );
		}
	}
	mergeGlob.listHead = NULL;
	*visGroupList = mergedList;
}

void MergeCopiesIntoTriSurfList( triSurf_t **listHead, const vec3_t mins, const vec3_t maxs, bool (*SkipCallback)( triSurf_t *surf ), int (*mergeCallback)( triSurf_t **surfs, intWinding_t **windings, int surfCount, triSurf_t *baseSurf, intWinding_t *baseWinding, bool done ) )
{
	triSurf_t	*surf;
	triSurf_t	*next;
	int			ptCount;
	int			surfIndex;

	bool done;
	BuildMergeGridTree( *listHead, mins, maxs );
	done = false;
	for ( surf = *listHead; surf; surf = next )
	{
		next = surf->visGroupNext;
		if ( SkipCallback( surf ) )
			continue;
		CollectMergeGroupCopies( surf );
		if ( !mergeGlob.surfCount )
			continue;
		ptCount = surf->w->ptCount;
		MergeTriSurfGroup( mergeGlob.holeMode, surf, mergeCallback, done );
		if ( surf->w->ptCount != ptCount && !SimplifyMergedTriSurf( surf, 0.1f ) )
		{
			UnlinkTriSurf( surf, listHead );
			FreeTriSurf( surf );
		}
		for ( surfIndex = 0; surfIndex < mergeGlob.surfCount; surfIndex++ )
			FreeTriSurf( mergeGlob.surfs[surfIndex] );
	}
}

void BeginConcaveMerge( int surfLimit, bool (*GroupableCallback)( const triSurf_t *surf0, const triSurf_t *surf1 ), int holeMode )
{
	assert( mergeGlob.GroupableCallback == NULL );
	assert( mergeGlob.surfs == NULL );
	mergeGlob.GroupableCallback = GroupableCallback;
	mergeGlob.holeMode = holeMode;
	mergeGlob.surfLimit = surfLimit;
	mergeGlob.surfs = new triSurf_t *[surfLimit];
	if ( !mergeGlob.surfs )
		Error( "Couldn't allocate memory for merging up to %i windings\n", surfLimit );
	InitTJunc();
}

void EndConcaveMerge( void )
{
	ShutdownTJunc();
	assert( mergeGlob.surfs != NULL );
	delete[] mergeGlob.surfs;
	mergeGlob.surfs = NULL;
	mergeGlob.GroupableCallback = NULL;
}

void FlushMergeSurfsToVisGroup( triSurf_t **visGroupList )
{
	int			surfIndex;
	triSurf_t	*surf;

	assert( visGroupList );
	for ( surfIndex = 0; surfIndex < mergeGlob.surfCount; surfIndex++ )
	{
		surf = mergeGlob.surfs[surfIndex];
		surf->visGroupNext = *visGroupList;
		if ( surf->visGroupNext )
			surf->visGroupNext->visGroupPrev = surf;
		*visGroupList = surf;
	}
	ClearMergeSurfs();
}
