#include "cmdlib.h"
#include <windows.h>
#include <float.h>
#include "mathlib.h"

#include "polylib.h"

#include "../src/universal/com_math.h"
#include "../src/universal/com_convexhull.h"
#include "../src/universal/assertive.h"
#include "../src/qcommon/qfiles.h"

#include "winding_list.h"

enum { MAX_HULL_WINDING_POINTS = 64 };

static int windingCount;

#define	BOGUS_RANGE	WORLD_SIZE

/*
=============
AllocWinding
=============
*/
winding_t *AllocWinding(unsigned int count)
{
	unsigned int size = sizeof(vec3_t) * count + sizeof(unsigned int);
	++windingCount;
	winding_t *w = (winding_t *)malloc(size);
	if (!w)
		Error("out of memory: winding_t\n");
	w->ptCount = 0;
	return w;
}

void FreeWinding(winding_t *w)
{
	--windingCount;
	free(w);
}

HullWindingNode *AllocWindingListNode()
{
	HullWindingNode *node = (HullWindingNode *)malloc(sizeof(*node));
	if (!node)
		Error("Out of memory");
	node->winding = 0;
	node->next = 0;
	return node;
}

void FreeWindingListNode( HullWindingNode *node )
{
	free( node );
}

/*
============
RemoveColinearPoints
============
*/
void	RemoveColinearPoints (winding_t *w)
{
	int		i, j, idx;
	vec3_t	vec1, v2;
	int		nump;
	vec3_t	pos[MAX_POINTS_ON_WINDING];

	nump = 0;
	for (i=0 ; i<w->ptCount ; i++)
	{
		j = (i+1)%w->ptCount;
		idx = (i+w->ptCount-1)%w->ptCount;
		Vec3Sub (w->pts[j], w->pts[i], vec1);
		Vec3Sub (w->pts[i], w->pts[idx], v2);
		Vec3Normalize(vec1);
		Vec3Normalize(v2);
		if (Vec3Dot(vec1, v2) < 0.999f)
		{
			Vec3Copy (w->pts[i], pos[nump]);
			nump++;
		}
	}

	if (nump == w->ptCount)
		return;

	w->ptCount = nump;
	memcpy (w->pts, pos, nump*sizeof(pos[0]));
}

/*
============
WindingPlane
============
*/
int WindingPlane( winding_t *w, vec4_t plane )
{
	return PlaneFromPoints( plane, w->pts[0], w->pts[1], w->pts[2] );
}

/*
=============
WindingPlaneArea
=============
*/
float WindingPlaneArea( winding_t *w, vec4_t plane )
{
	float area;
	unsigned int ptIndex;
	vec3_t va, vb, vc;
	Vec3Clear( plane );
	for ( ptIndex = 2; ptIndex < w->ptCount; ++ptIndex )
	{
		Vec3Sub( w->pts[ptIndex-1], w->pts[0], va );
		Vec3Sub( w->pts[ptIndex], w->pts[0], vb );
		Vec3Cross( vb, va, vc );
		Vec3Add( vc, plane, plane );
	}
	area = Vec3Normalize( plane ) * 0.5;
	plane[3] = Vec3Dot( w->pts[0], plane );
	return area;
}

qboolean WindingPlaneFromPoints( winding_t *w, vec4_t plane )
{
	return WindingPlaneArea( w, plane ) != 0 ? qtrue : qfalse;
}

/*
=============
WindingArea
=============
*/
vec_t	WindingArea (winding_t *w)
{
	int		i;
	vec3_t	d1, d2, cross;
	vec_t	total;

	total = 0;
	for (i=2 ; i<w->ptCount ; i++)
	{
		Vec3Sub (w->pts[i-1], w->pts[0], d1);
		Vec3Sub (w->pts[i], w->pts[0], d2);
		Vec3Cross (d1, d2, cross);
		total += 0.5f * Vec3Length( cross );
	}
	return total;
}

/*
=============
WindingAreaWithKnownNormal
=============
*/
vec_t	WindingAreaWithKnownNormal (const winding_t *w, const vec3_t normal)
{
	int		i;
	vec3_t	d1, d2, cross;
	vec_t	total;

	total = 0;
	for (i=2 ; i<w->ptCount ; i++)
	{
		Vec3Sub (w->pts[i-1], w->pts[0], d1);
		Vec3Sub (w->pts[i], w->pts[0], d2);
		Vec3Cross (d2, d1, cross);
		total += Vec3Dot( cross, normal );
	}
	return total * 0.5f;
}

bool WindingCornerIsConcave( const winding_t *w, int i0, int i1, int i2, const vec3_t normal )
{
	vec3_t va, vb, vc;
	float area;
	Vec3Sub( w->pts[i1], w->pts[i0], va );
	Vec3Sub( w->pts[i2], w->pts[i0], vb );
	Vec3Cross( vb, va, vc );
	area = Vec3Dot( vc, normal );
	if ( area >= -0.001f )
		return false;
	return true;
}

bool WindingIsConvex( const winding_t *w, const vec3_t normal )
{
	if ( WindingCornerIsConcave( w, w->ptCount-2, w->ptCount-1, 0, normal ) )
		return false;
	if ( WindingCornerIsConcave( w, w->ptCount-1, 0, 1, normal ) )
		return false;
	for ( unsigned int i = 2; i < w->ptCount; ++i )
	{
		if ( WindingCornerIsConcave( w, i-2, i-1, i, normal ) )
			return false;
	}
	return true;
}

/*
=============
WindingBounds
=============
*/
void WindingBounds(winding_t *w, vec3_t mins, vec3_t maxs)
{
	int i;
	assert(w);
	assert(w->ptCount > 0);
	Vec3Copy(w->pts[0], mins);
	Vec3Copy(w->pts[0], maxs);
	for (i = 1; i < w->ptCount; i++)
		AddPointToBounds(w->pts[i], mins, maxs);
}

/*
=============
WindingCenter
=============
*/
void	WindingCenter (winding_t *w, vec3_t center)
{
	int		i;

	Vec3Clear (center);
	for (i=0 ; i<w->ptCount ; i++)
		Vec3Add (w->pts[i], center, center);

	Vec3Scale (center, 1.0f/w->ptCount, center);
}

/*
=================
BaseWindingForPlane
=================
*/
winding_t *BaseWindingForPlane (vec3_t normal, vec_t dist)
{
	int		i, x;
	vec_t	max, v;
	vec3_t	org, vright, vup;
	winding_t	*w;

// find the major axis

	max = -BOGUS_RANGE;
	x = -1;
	for (i=0 ; i<3; i++)
	{
		v = fabs(normal[i]);
		if (v > max)
		{
			x = i;
			max = v;
		}
	}
	if (x==-1)
		Error ("BaseWindingForPlane: no axis found");

	Vec3Clear (vup);
	switch (x)
	{
	case 0:
	case 1:
		vup[2] = 1;
		break;
	case 2:
		vup[0] = 1;
		break;
	}

	v = Vec3Dot (vup, normal);
	Vec3Mad (vup, -v, normal, vup);
	Vec3Normalize (vup);

	Vec3Scale (normal, dist, org);

	Vec3Cross (vup, normal, vright);

	Vec3Scale (vup, MAX_WORLD_COORD, vup);
	Vec3Scale (vright, MAX_WORLD_COORD, vright);

// project a really big	axis aligned box onto the plane
	w = AllocWinding (4);

	Vec3Sub (org, vright, w->pts[0]);
	Vec3Add (w->pts[0], vup, w->pts[0]);

	Vec3Add (org, vright, w->pts[1]);
	Vec3Add (w->pts[1], vup, w->pts[1]);

	Vec3Add (org, vright, w->pts[2]);
	Vec3Sub (w->pts[2], vup, w->pts[2]);

	Vec3Sub (org, vright, w->pts[3]);
	Vec3Sub (w->pts[3], vup, w->pts[3]);

	w->ptCount = 4;

	return w;
}

winding_t *WindingFromPoints( const vec3_t normal, const vec3_t *xyz, unsigned int xyzCount )
{
	vec2_t proj[MAX_HULL_WINDING_POINTS];
	unsigned int pointOrder[MAX_HULL_WINDING_POINTS], hullOrder[MAX_HULL_WINDING_POINTS];
	unsigned int hullCount, i;
	int x, y, i0, i1, i2;
	vec4_t plane;
	winding_t *w, *reversed;
	assertWithInt( xyzCount <= ARRAY_COUNT( proj ), xyzCount );
	Vec3ProjectionCoords( normal, &x, &y );
	for ( i = 0; i < xyzCount; ++i )
		Vec2Set( proj[i], xyz[i][x], xyz[i][y] );
	hullCount = Com_ConvexHullOrder( proj, pointOrder, xyzCount, hullOrder );
	assertMsg( hullCount <= xyzCount, "%i, %i", hullCount, xyzCount );
	w = AllocWinding( hullCount );
	w->ptCount = hullCount;
	for ( i = 0; i < hullCount; ++i )
		Vec3Copy( xyz[hullOrder[i]], w->pts[i] );
	if ( WindingLargestTriangle( w->pts, w->ptCount, normal, &i0, &i1, &i2 ) < 0.001f )
	{
		FreeWinding( w );
		return NULL;
	}
	PlaneFromPoints( plane, w->pts[i0], w->pts[i1], w->pts[i2] );
	if ( Vec3Dot( plane, normal ) < 0 )
	{
		reversed = ReverseWinding( w );
		FreeWinding( w );
		w = reversed;
	}
	return w;
}

winding_t *BuildWindingListHull( const vec3_t normal, const HullWindingNode *list )
{
	vec3_t xyz[MAX_HULL_WINDING_POINTS];
	unsigned int xyzCount;
	const HullWindingNode *node;
	winding_t *w;
	assert( list );
	if ( !list->next )
		return CopyWinding( list->winding );
	xyzCount = 0;
	for ( node = list; node; node = node->next )
	{
		if ( xyzCount + node->winding->ptCount > ARRAY_COUNT( xyz ) )
		{
			assert( xyzCount );
			w = WindingFromPoints( normal, xyz, xyzCount );
			if ( w->ptCount + node->winding->ptCount > ARRAY_COUNT( xyz ) )
				Error( "convex hull has too many vertices" );
			memcpy( xyz, w->pts, sizeof(xyz[0]) * w->ptCount );
			xyzCount = w->ptCount;
			FreeWinding( w );
		}
		memcpy( xyz + xyzCount, node->winding->pts, sizeof(xyz[0]) * node->winding->ptCount );
		xyzCount += node->winding->ptCount;
	}
	return WindingFromPoints( normal, xyz, xyzCount );
}

static int IntersectWindingBoundsPlanes( const vec4_t plane, const vec3_t mins, const vec3_t maxs, const vec4_t boundsPlanes[2][3], int axis0, int axis1, vec3_t *xyz );

winding_t *WindingForPlaneAndBounds( const vec4_t plane, const vec3_t mins, const vec3_t maxs )
{
	vec4_t planes[2][3];
	vec3_t xyz[12];
	int xyzCount;
	Vec4Set( planes[0][0], 1, 0, 0, maxs[0] );
	Vec4Set( planes[0][1], 0, 1, 0, maxs[1] );
	Vec4Set( planes[0][2], 0, 0, 1, maxs[2] );
	Vec4Set( planes[1][0], -1, 0, 0, -mins[0] );
	Vec4Set( planes[1][1], 0, -1, 0, -mins[1] );
	Vec4Set( planes[1][2], 0, 0, -1, -mins[2] );
	xyzCount = 0;
	xyzCount += IntersectWindingBoundsPlanes( plane, mins, maxs, planes, 0, 1, xyz + xyzCount );
	xyzCount += IntersectWindingBoundsPlanes( plane, mins, maxs, planes, 1, 2, xyz + xyzCount );
	xyzCount += IntersectWindingBoundsPlanes( plane, mins, maxs, planes, 2, 0, xyz + xyzCount );
	if ( xyzCount < 3 )
		return NULL;
	return WindingFromPoints( plane, xyz, xyzCount );
}

static int IntersectWindingBoundsPlanes( const vec4_t plane, const vec3_t mins, const vec3_t maxs, const vec4_t boundsPlanes[2][3], int axis0, int axis1, vec3_t *xyz )
{
	const float *planes[3];
	int xyzCount;
	xyzCount = 0;
	planes[0] = plane;
	planes[1] = boundsPlanes[0][axis0];
	planes[2] = boundsPlanes[0][axis1];
	if ( IntersectPlanes( planes, xyz[xyzCount] ) && PointInBounds( xyz[xyzCount], mins, maxs ) )
		++xyzCount;
	planes[2] = boundsPlanes[1][axis1];
	if ( IntersectPlanes( planes, xyz[xyzCount] ) && PointInBounds( xyz[xyzCount], mins, maxs ) )
		++xyzCount;
	planes[1] = boundsPlanes[1][axis0];
	if ( IntersectPlanes( planes, xyz[xyzCount] ) && PointInBounds( xyz[xyzCount], mins, maxs ) )
		++xyzCount;
	planes[2] = boundsPlanes[0][axis1];
	if ( IntersectPlanes( planes, xyz[xyzCount] ) && PointInBounds( xyz[xyzCount], mins, maxs ) )
		++xyzCount;
	return xyzCount;
}

winding_t *AxisAlignedWindingForBounds( const vec3_t mins, const vec3_t maxs, int x, int y, int z, float dist )
{
	winding_t *w;
	w = AllocWinding( 4 );
	w->ptCount = 4;
	w->pts[0][x] = mins[x];
	w->pts[0][y] = mins[y];
	w->pts[0][z] = dist;
	w->pts[1][x] = maxs[x];
	w->pts[1][y] = mins[y];
	w->pts[1][z] = dist;
	w->pts[2][x] = maxs[x];
	w->pts[2][y] = maxs[y];
	w->pts[2][z] = dist;
	w->pts[3][x] = mins[x];
	w->pts[3][y] = maxs[y];
	w->pts[3][z] = dist;
	return w;
}

/*
==================
CopyWinding
==================
*/
winding_t *CopyWinding(const winding_t *w)
{
	unsigned int size;
	winding_t *copy;
	copy = AllocWinding(w->ptCount);
	size = (unsigned int)((winding_t *)0)->pts[w->ptCount];
	memcpy(copy, w, size);
	return copy;
}

/*
==================
ReverseWinding
==================
*/
winding_t	*ReverseWinding (winding_t *w)
{
	int			i;
	winding_t	*c;

	c = AllocWinding (w->ptCount);
	for (i=0 ; i<w->ptCount ; i++)
	{
		Vec3Copy (w->pts[w->ptCount-1-i], c->pts[i]);
	}
	c->ptCount = w->ptCount;
	return c;
}

/*
=============
ClipWindingEpsilonInPlace
=============
*/
SideClassification ClipWindingEpsilonInPlace( const winding_t *in, const vec3_t normal, vec_t dist,
				vec_t epsilon, winding_t **front, winding_t **back )
{
	double	dists[MAX_POINTS_ON_WINDING+4];
	SideClassification sides[MAX_POINTS_ON_WINDING+4];
	int		counts[SIDE_CROSS + 1];
	double	dot;
	unsigned int j, i;
	const vec_t *p1, *p2;
	vec3_t	mid;
	winding_t	*f, *b;
	int		maxPts;
	qboolean	exactAxialPlane;
	int		axialPlaneAxis;
	vec_t	axialPlaneDistance;

	assert( in );
	assert( normal );
	assert( Vec3LengthSq( normal ) > 0 );
	assert( front );
	assert( back );

	counts[SIDE_FRONT] = 0;
	counts[SIDE_BACK] = 0;
	counts[SIDE_ON] = 0;

	// determine sides for each point
	for (j=0 ; j<in->ptCount ; j++)
	{
		dot = Vec3Dot (in->pts[j], normal);
		dot -= dist;
		dists[j] = dot;
		if (dot > epsilon)
			sides[j] = SIDE_FRONT;
		else if (dot < -epsilon)
			sides[j] = SIDE_BACK;
		else
			sides[j] = SIDE_ON;
		counts[sides[j]]++;
	}
	sides[j] = sides[0];
	dists[j] = dists[0];

	if (!counts[SIDE_FRONT])
		return counts[SIDE_BACK] ? SIDE_BACK : SIDE_ON;
	if (!counts[SIDE_BACK])
		return SIDE_FRONT;

	// avoid round off error when possible
	exactAxialPlane = qtrue;
	axialPlaneAxis = -1;
	axialPlaneDistance = 0;
	for (i=0 ; i<3 ; i++)
	{
		if (normal[i] == 1)
		{
			axialPlaneAxis = i;
			axialPlaneDistance = dist;
		}
		else if (normal[i] == -1)
		{
			axialPlaneAxis = i;
			axialPlaneDistance = -dist;
		}
		else if (normal[i] != 0)
		{
			exactAxialPlane = qfalse;
			break;
		}
	}
	assertWithInt( !exactAxialPlane || (axialPlaneAxis >= 0 && axialPlaneAxis < 3), axialPlaneAxis );

	maxPts = in->ptCount+4;	// cant use counts[0]+2 because of fp grouping errors
	f = AllocWinding (maxPts);
	b = AllocWinding (maxPts);

	for (j=0 ; j<in->ptCount ; j++)
	{
		p1 = in->pts[j];

		if (sides[j] == SIDE_ON)
		{
			Vec3Copy (p1, f->pts[f->ptCount]);
			f->ptCount++;
			Vec3Copy (p1, b->pts[b->ptCount]);
			b->ptCount++;
			continue;
		}

		if (sides[j] == SIDE_FRONT)
		{
			Vec3Copy (p1, f->pts[f->ptCount]);
			f->ptCount++;
		}
		if (sides[j] == SIDE_BACK)
		{
			Vec3Copy (p1, b->pts[b->ptCount]);
			b->ptCount++;
		}

		if (sides[j+1] == SIDE_ON || sides[j+1] == sides[j])
			continue;

		// generate a split point
		p2 = in->pts[(j+1)%in->ptCount];

		for (i=0 ; i<3 ; i++)
			mid[i] = (dists[j]*p2[i] - dists[j+1]*p1[i]) / (dists[j] - dists[j+1]);
		if (exactAxialPlane)
			mid[axialPlaneAxis] = axialPlaneDistance;

		Vec3Copy (mid, f->pts[f->ptCount]);
		f->ptCount++;
		Vec3Copy (mid, b->pts[b->ptCount]);
		b->ptCount++;
	}

	assertMsg( f->ptCount <= maxPts, "%i, %i", f->ptCount, maxPts );
	assertMsg( b->ptCount <= maxPts, "%i, %i", b->ptCount, maxPts );
	assertWithInt( f->ptCount <= MAX_POINTS_ON_WINDING, f->ptCount );
	assertWithInt( b->ptCount <= MAX_POINTS_ON_WINDING, b->ptCount );

	*front = f;
	*back = b;
	return SIDE_CROSS;
}

SideClassification ClipWindingEpsilon(const winding_t *in, const float normal[3], float dist, float epsilon, winding_t **front, winding_t **back, int keepOn)
{
	SideClassification side = ClipWindingEpsilonInPlace(in, normal, dist, epsilon, front, back);
	if (side == SIDE_BACK)
	{
		*front = 0;
		*back = CopyWinding(in);
	}
	else if (side != SIDE_CROSS)
	{
		*front = CopyWinding(in);
		if (keepOn && side == SIDE_ON)
			*back = CopyWinding(in);
		else
			*back = 0;
	}
	return side;
}

/*
=============
ChopWindingInPlace
=============
*/
void ChopWindingInPlace (winding_t **inout, const vec3_t normal, vec_t dist, vec_t epsilon)
{
	winding_t	*in;
	vec_t	dists[MAX_POINTS_ON_WINDING+4];
	int		sides[MAX_POINTS_ON_WINDING+4];
	int		counts[3];
	vec_t	dot;
	unsigned int i, j;
	vec_t	*p1, *p2;
	vec3_t	mid;
	winding_t	*f;
	unsigned int maxPts;

	in = *inout;
	counts[0] = counts[1] = counts[2] = 0;

	// determine sides for each point
	for (i=0 ; i<in->ptCount ; i++)
	{
		dot = Vec3Dot (in->pts[i], normal);
		dot -= dist;
		dists[i] = dot;
		if (dot > epsilon)
			sides[i] = SIDE_FRONT;
		else if (dot < -epsilon)
			sides[i] = SIDE_BACK;
		else
		{
			sides[i] = SIDE_ON;
		}
		counts[sides[i]]++;
	}
	sides[i] = sides[0];
	dists[i] = dists[0];

	if (!counts[0])
	{
		FreeWinding (in);
		*inout = NULL;
		return;
	}
	if (!counts[1])
		return;		// inout stays the same

	maxPts = in->ptCount+4;	// cant use counts[0]+2 because
	// of fp grouping errors

	f = AllocWinding (maxPts);

	for (i=0 ; i<in->ptCount ; i++)
	{
		p1 = in->pts[i];

		if (sides[i] == SIDE_ON)
		{
			Vec3Copy (p1, f->pts[f->ptCount]);
			f->ptCount++;
			continue;
		}

		if (sides[i] == SIDE_FRONT)
		{
			Vec3Copy (p1, f->pts[f->ptCount]);
			f->ptCount++;
		}

		if (sides[i+1] == SIDE_ON || sides[i+1] == sides[i])
			continue;

		// generate a split point
		p2 = in->pts[(i+1)%in->ptCount];

		for (j=0 ; j<3 ; j++)
		{	// avoid round off error when possible
			if (normal[j] == 1)
				mid[j] = dist;
			else if (normal[j] == -1)
				mid[j] = -dist;
			else
				mid[j] = (dists[i]*p2[j] - dists[i+1]*p1[j]) / (dists[i]-dists[i+1]);
		}

		Vec3Copy (mid, f->pts[f->ptCount]);
		f->ptCount++;
	}

	assertMsg( f->ptCount <= maxPts, "%i, %i", f->ptCount, maxPts );
	if (f->ptCount > MAX_POINTS_ON_WINDING)
		Error ("ClipWinding: MAX_POINTS_ON_WINDING");

	FreeWinding (in);
	*inout = f;
}

/*
=================
ChopWindingToBounds

Clips the winding to the box, one axial plane at a time;
*w is NULL if nothing is left.
=================
*/
void ChopWindingToBounds( winding_t **w, const vec3_t mins, const vec3_t maxs, float epsilon )
{
	vec3_t normal;
	Vec3Set( normal, 1, 0, 0 );
	ChopWindingInPlace( w, normal, mins[0], epsilon );
	if ( !*w ) return;
	Vec3Set( normal, -1, 0, 0 );
	ChopWindingInPlace( w, normal, -maxs[0], epsilon );
	if ( !*w ) return;
	Vec3Set( normal, 0, 1, 0 );
	ChopWindingInPlace( w, normal, mins[1], epsilon );
	if ( !*w ) return;
	Vec3Set( normal, 0, -1, 0 );
	ChopWindingInPlace( w, normal, -maxs[1], epsilon );
	if ( !*w ) return;
	Vec3Set( normal, 0, 0, 1 );
	ChopWindingInPlace( w, normal, mins[2], epsilon );
	if ( !*w ) return;
	Vec3Set( normal, 0, 0, -1 );
	ChopWindingInPlace( w, normal, -maxs[2], epsilon );
}

/*
=================
ChopWinding

Returns the fragment of in that is on the front side
of the cliping plane.  The original is freed.
=================
*/
winding_t	*ChopWinding (winding_t *in, vec3_t normal, vec_t dist)
{
	winding_t	*f, *b;

	ClipWindingEpsilon (in, normal, dist, ON_EPSILON, &f, &b, qfalse);
	FreeWinding (in);
	if (b)
		FreeWinding (b);
	return f;
}

/*
============
WindingMaxPlaneDistance
============
*/
float WindingMaxPlaneDistance( const winding_t *w, const vec3_t normal, float dist )
{
	float maxDist = 0;
	unsigned int i;
	float d;
	for ( i = 0; i < w->ptCount; ++i )
	{
		d = Vec3Dot( w->pts[i], normal ) - dist;
		if ( d < 0 )
			d = -d;
		if ( maxDist < d )
			maxDist = d;
	}
	return maxDist;
}

void WindingDistanceBounds( winding_t *w, const vec3_t normal, vec_t dist, vec_t *minDist, vec_t *maxDist )
{
	int		i;
	vec_t	d;

	*minDist = FLT_MAX;
	*maxDist = -FLT_MAX;
	for ( i = 0; i < w->ptCount; i++ )
	{
		d = Vec3Dot( w->pts[i], normal ) - dist;
		if ( *minDist > d )
			*minDist = d;
		if ( *maxDist < d )
			*maxDist = d;
	}
}

/*
============
WindingOnPlaneSide
============
*/
int		WindingOnPlaneSide (winding_t *w, vec3_t normal, vec_t dist)
{
	qboolean	front, back;
	int			i;
	vec_t		d;

	front = qfalse;
	back = qfalse;
	for (i=0 ; i<w->ptCount ; i++)
	{
		d = Vec3Dot (w->pts[i], normal) - dist;
		if (d < -ON_EPSILON)
		{
			if (front)
				return SIDE_CROSS;
			back = qtrue;
			continue;
		}
		if (d > ON_EPSILON)
		{
			if (back)
				return SIDE_CROSS;
			front = qtrue;
			continue;
		}
	}

	if (back)
		return SIDE_BACK;
	if (front)
		return SIDE_FRONT;
	return SIDE_ON;
}

/*
============
WindingIsOnPlane
============
*/
qboolean WindingIsOnPlane( winding_t *w, const vec3_t normal, vec_t dist, vec_t epsilon )
{
	int		i;
	vec_t	d;
	vec_t epsilonSq;

	epsilonSq = epsilon * epsilon;
	for ( i = 0; i < w->ptCount; i++ )
	{
		d = Vec3Dot( normal, w->pts[i] ) - dist;
		if ( d * d > epsilonSq )
			return qfalse;
	}
	return qtrue;
}

/*
============
SnapWindingToPlane
============
*/
void SnapWindingToPlane( winding_t *w, const vec3_t normal, vec_t dist )
{
	vec_t	d;

	assert( w );
	assert( normal );

	for ( int i = 0; i < w->ptCount; i++ )
	{
		d = Vec3Dot( normal, w->pts[i] ) - dist;
		Vec3Mad( w->pts[i], -d, normal, w->pts[i] );
		w->pts[i][0] = FudgeFloat( w->pts[i][0], 8, 12 );
		w->pts[i][1] = FudgeFloat( w->pts[i][1], 8, 12 );
		w->pts[i][2] = FudgeFloat( w->pts[i][2], 8, 12 );
	}
}

/*
=================
AddWindingToConvexHull

Both w and *hull are on the same plane
=================
*/
#define	MAX_HULL_POINTS		128

void	AddWindingToConvexHull( winding_t *w, winding_t **hull, vec3_t normal ) {
	int			i, j, k;
	float		*p, *copy;
	vec3_t		dir;
	float		d;
	unsigned int	numHullPoints, numNew;
	vec3_t		hullPoints[MAX_HULL_POINTS];
	vec3_t		newHullPoints[MAX_HULL_POINTS];
	vec3_t		hullDirs[MAX_HULL_POINTS];
	qboolean	hullSide[MAX_HULL_POINTS];
	qboolean	outside;

	if ( !*hull ) {
		*hull = CopyWinding( w );
		return;
	}

	numHullPoints = (*hull)->ptCount;
	memcpy( hullPoints, (*hull)->pts, numHullPoints * sizeof(vec3_t) );

	for ( i = 0 ; i < w->ptCount ; i++ ) {
		p = w->pts[i];

		// calculate hull side vectors
		for ( j = 0 ; j < numHullPoints ; j++ ) {
			k = ( j + 1 ) % numHullPoints;

			Vec3Sub( hullPoints[k], hullPoints[j], dir );
			Vec3Normalize( dir );
			Vec3Cross( normal, dir, hullDirs[j] );
		}

		outside = qfalse;
		for ( j = 0 ; j < numHullPoints ; j++ ) {
			Vec3Sub( p, hullPoints[j], dir );
			d = Vec3Dot( dir, hullDirs[j] );
			if ( d >= ON_EPSILON ) {
				outside = qtrue;
			}
			if ( d >= -ON_EPSILON ) {
				hullSide[j] = qtrue;
			} else {
				hullSide[j] = qfalse;
			}
		}

		// if the point is effectively inside, do nothing
		if ( !outside ) {
			continue;
		}

		// find the back side to front side transition
		for ( j = 0 ; j < numHullPoints ; j++ ) {
			if ( !hullSide[ j % numHullPoints ] && hullSide[ (j + 1) % numHullPoints ] ) {
				break;
			}
		}
		if ( j == numHullPoints ) {
			continue;
		}

		// insert the point here
		Vec3Copy( p, newHullPoints[0] );
		numNew = 1;

		// copy over all points that aren't double fronts
		j = (j+1)%numHullPoints;
		for ( k = 0 ; k < numHullPoints ; k++ ) {
			if ( hullSide[ (j+k) % numHullPoints ] && hullSide[ (j+k+1) % numHullPoints ] ) {
				continue;
			}
			copy = hullPoints[ (j+k+1) % numHullPoints ];
			Vec3Copy( copy, newHullPoints[numNew] );
			numNew++;
		}

		numHullPoints = numNew;
		memcpy( hullPoints, newHullPoints, numHullPoints * sizeof(vec3_t) );
	}

	FreeWinding( *hull );
	*hull = AllocWinding( numHullPoints );
	(*hull)->ptCount = numHullPoints;
	memcpy( (*hull)->pts, hullPoints, numHullPoints * sizeof(vec3_t) );
}

// snapping windings to the integer grid

/*
=============
CheckWindingPlane
=============
*/
void CheckWindingPlane( winding_t *w, vec3_t normal, vec_t dist ) {
	int		i;
	vec_t	error;

	if ( !w )
		return;

	for ( i = 0; i < w->ptCount; i++ ) {
		error = Vec3Dot( w->pts[i], normal ) - dist;
		assertWithFloat( I_fabs( error ) < I_fmax( 0.1f, 0.00001f * I_fabs( dist ) ), error );
	}
}

/*
=============
ColinearEdge
=============
*/
int ColinearEdge( vec3_t pointA, vec3_t pointB, vec3_t lineEnd, vec_t tolerance ) {
	vec3_t delta, direction, projectedPos, perpDist;
	float length;
	Vec3Sub( pointB, pointA, delta );
	Vec3Sub( lineEnd, pointA, direction );
	length = Vec3Normalize( direction );
	if ( length == 0 ) {
		return 0;
	}
	length = Vec3Dot( delta, direction );
	Vec3Scale( direction, length, projectedPos );
	Vec3Sub( delta, projectedPos, perpDist );
	length = Vec3Length( perpDist );
	if ( length < tolerance ) {
		return 1;
	}
	return 0;
}
/*
=============
ColinearEdge2D
=============
*/
int ColinearEdge2D( vec2_t pointA, vec2_t pointB, vec2_t lineEnd, vec_t tolerance ) {
	vec3_t delta, direction, projectedPos, perpDist;
	float length;
	Vec2Sub( pointB, pointA, delta );
	Vec2Sub( lineEnd, pointA, direction );
	length = Vec2Normalize( direction );
	if ( length == 0 ) {
		return 0;
	}
	length = Vec2Dot( delta, direction );
	Vec2Scale( direction, length, projectedPos );
	Vec2Sub( delta, projectedPos, perpDist );
	length = Vec2Length( perpDist );
	if ( length < tolerance ) {
		return 1;
	}
	return 0;
}

/*
=============
WindingMinimumWidth
=============
*/
float WindingMinimumWidth( const winding_t *w, const vec3_t normal )
{
	unsigned int i, idx, next;
	vec3_t edge;
	vec4_t edgePlane;
	float minWidth, edgeLen, maxDist, dist;
	assert( w );
	assert( w->ptCount >= 3 );
	minWidth = FLT_MAX;
	for ( idx = w->ptCount - 1, i = 0; i < w->ptCount; idx = i, i++ )
	{
		Vec3Sub( w->pts[i], w->pts[idx], edge );
		Vec3Cross( edge, normal, edgePlane );
		edgeLen = Vec3Normalize( edgePlane );
		edgePlane[3] = Vec3Dot( edgePlane, w->pts[idx] );
		next = (i + 1) % w->ptCount;
		maxDist = -FLT_MAX;
		do
		{
			dist = Vec3Dot( w->pts[next], edgePlane ) - edgePlane[3];
			assertWithFloat( dist >= -0.1f || edgeLen < 1.0f, dist );
			if ( dist < maxDist )
				break;
			maxDist = dist;
			next = (next + 1) % w->ptCount;
		} while ( next != idx );
		if ( minWidth > maxDist )
			minWidth = maxDist;
	}
	return minWidth;
}

/*
=============
PointsInFrontOfPlane
=============
*/
qboolean PointsInFrontOfPlane( vec3_t *points, int pointCount, const vec3_t normal, vec_t dist, vec_t epsilon ) {
	int i;
	vec_t d;
	for ( i = 0; i < pointCount; i++ ) {
		d = Vec3Dot( points[i], normal ) - dist;
		if ( d < -epsilon )
			return qfalse;
	}
	return qtrue;
}

/*
=============
PointsBehindPlane
=============
*/
qboolean PointsBehindPlane( vec3_t *points, int pointCount, const vec3_t normal, vec_t dist, vec_t epsilon ) {
	int i;
	vec_t d;

	for ( i = 0; i < pointCount; i++ ) {
		d = Vec3Dot( points[i], normal ) - dist;
		if ( d > epsilon )
			return qfalse;
	}
	return qtrue;
}

/*
=============
WindingEdgeSeparates

True if one of the edge planes of w puts all of other on its front side
=============
*/
qboolean WindingEdgeSeparates( winding_t *w, winding_t *other, const vec3_t normal, vec_t epsilon ) {
	int corner;
	vec3_t edgeVec;
	vec4_t sepPlane;
	float smallTol, maxDepth;
	float bounds[2];

	smallTol = epsilon * 0.01f;
	for ( corner = 0; corner < w->ptCount; corner++ ) {
		Vec3Sub( w->pts[(corner + 1) % w->ptCount], w->pts[corner], edgeVec );
		Vec3Cross( normal, edgeVec, sepPlane );
		Vec3Normalize( sepPlane );
		sepPlane[3] = Vec3Dot( sepPlane, w->pts[corner] );
		WindingDistanceBounds( other, sepPlane, sepPlane[3], &bounds[0], &bounds[1] );
		if ( bounds[0] >= -smallTol )
			return qtrue;
		if ( bounds[0] > -epsilon && bounds[1] > bounds[0] * -3.0 ) {
			maxDepth = WindingMaxPlaneDistance( w, sepPlane, sepPlane[3] );
			if ( bounds[0] > maxDepth * -0.25 )
				return qtrue;
		}
	}
	return qfalse;
}

/*
=============
CoplanarWindingsDisjoint
=============
*/
qboolean CoplanarWindingsDisjoint( winding_t *a, winding_t *b, const vec3_t normal, vec_t epsilon ) {
	return (qboolean)(WindingEdgeSeparates( a, b, normal, epsilon ) || WindingEdgeSeparates( b, a, normal, epsilon ));
}

/*
=============
WindingContainsWinding

True if every point of inner is behind all edge planes of outer
=============
*/
qboolean WindingContainsWinding( winding_t *outer, winding_t *inner, const vec3_t normal, vec_t epsilon ) {
	int i, k;
	vec3_t edge;
	vec4_t sepPlane;

	for ( i = 0; i < outer->ptCount; i++ ) {
		Vec3Sub( outer->pts[(i + 1) % outer->ptCount], outer->pts[i], edge );
		Vec3Cross( normal, edge, sepPlane );
		Vec3Normalize( sepPlane );
		sepPlane[3] = Vec3Dot( sepPlane, outer->pts[i] ) + epsilon;
		for ( k = 0; k < inner->ptCount; k++ ) {
			if ( Vec3Dot( inner->pts[k], sepPlane ) > sepPlane[3] )
				return qfalse;
		}
	}
	return qtrue;
}

/*
=============
WindingsAreEqual
=============
*/
qboolean WindingsAreEqual( winding_t *a, winding_t *b, const vec3_t normal, vec_t epsilon ) {
	return (qboolean)(WindingContainsWinding( a, b, normal, epsilon ) && WindingContainsWinding( b, a, normal, epsilon ));
}

/*
=============
WindingLargestTriangle
=============
*/
vec_t WindingLargestTriangle( const vec3_t *xyz, int pointCount, const vec3_t normal, int *i0, int *i1, int *i2 ) {
	int		i, j, k;
	vec_t	area, areaBest;
	vec3_t	va, vb, vc;

	*i0 = 0;
	*i1 = 1;
	*i2 = 2;
	areaBest = 0;
	for ( k = 2; k < pointCount; k++ ) {
		for ( j = 1; j < k; j++ ) {
			Vec3Sub( xyz[k], xyz[j], vb );
			for ( i = 0; i < j; i++ ) {
				Vec3Sub( xyz[i], xyz[j], va );
				Vec3Cross( va, vb, vc );
				area = fabs( Vec3Dot( vc, normal ) );
				if ( area > areaBest ) {
					areaBest = area;
					*i0 = i;
					*i1 = j;
					*i2 = k;
				}
			}
		}
	}
	return areaBest;
}

/*
=============
WindingContainsAnyPoint

False if every point is outside one of the edges of w
=============
*/
qboolean WindingContainsAnyPoint( winding_t *w, const vec3_t normal, vec_t dist, vec3_t *points, unsigned int ptCount ) {
	byte	culled[16384];
	int		culledCount;
	int		j, prev, idx;
	vec3_t	edge;
	vec4_t	sepPlane;

	assertWithInt( ptCount <= ARRAY_COUNT( culled ), ptCount );

	memset( culled, 0, ptCount );
	culledCount = 0;
	for ( prev = w->ptCount - 1, j = 0; j < w->ptCount; prev = j, j++ ) {
		Vec3Sub( w->pts[j], w->pts[prev], edge );
		if ( Vec3LengthSq( edge ) < ON_EPSILON )
			continue;
		Vec3Cross( normal, edge, sepPlane );
		Vec3Normalize( sepPlane );
		sepPlane[3] = Vec3Dot( sepPlane, w->pts[j] );
		for ( idx = 0; idx < ptCount; idx++ ) {
			if ( culled[idx] )
				continue;
			if ( Vec3Dot( sepPlane, points[idx] ) > sepPlane[3] + ON_EPSILON ) {
				culled[idx] = qtrue;
				culledCount++;
				if ( culledCount == ptCount )
					return qfalse;
			}
		}
	}
	return qtrue;
}

/*
============
RemoveDuplicatePoints
============
*/
void RemoveDuplicatePoints( winding_t *w, vec_t epsilon ) {
	int		ptIndex, lastKeptPtIndex;
	vec_t	epsilonSq;

	assert( w );
	assert( w->ptCount >= 3 );

	epsilonSq = epsilon * epsilon;
	while ( w->ptCount && Vec3DistanceSq( w->pts[0], w->pts[w->ptCount - 1] ) <= epsilonSq )
		w->ptCount--;

	if ( w->ptCount < 3 ) {
		w->ptCount = 0;
		return;
	}

	lastKeptPtIndex = 0;
	for ( ptIndex = 1; ptIndex < w->ptCount; ptIndex++ ) {
		if ( Vec3DistanceSq( w->pts[ptIndex], w->pts[lastKeptPtIndex] ) > epsilonSq ) {
			lastKeptPtIndex++;
			Vec3Copy( w->pts[ptIndex], w->pts[lastKeptPtIndex] );
		}
	}

	sanityCheckMsg( w->ptCount >= lastKeptPtIndex + 1, "%i, %i", w->ptCount, lastKeptPtIndex + 1 );
	w->ptCount = lastKeptPtIndex + 1;
}

void ProjectWindingTextureCoords( const winding_t *w, const vec4_t texVecs[2], vec2_t *coords )
{
	for ( unsigned int i = 0; i < w->ptCount; ++i )
	{
		coords[i][0] = (Vec3Dot( w->pts[i], texVecs[0] ) + texVecs[0][3]) * 1024.0;
		coords[i][1] = (Vec3Dot( w->pts[i], texVecs[1] ) + texVecs[1][3]) * 1024.0;
	}
}

bool InvertTextureProjection( const vec4_t plane, const vec4_t texVecs[2], vec3_t sAxis, vec3_t tAxis, vec3_t origin )
{
	double det;
	double scaledPlane[4];
	det = (texVecs[0][1] * texVecs[1][2] - texVecs[0][2] * texVecs[1][1]) * plane[0];
	det += (texVecs[0][2] * texVecs[1][0] - texVecs[0][0] * texVecs[1][2]) * plane[1];
	det += (texVecs[0][0] * texVecs[1][1] - texVecs[0][1] * texVecs[1][0]) * plane[2];
	if ( det == 0 )
		return false;
	scaledPlane[0] = plane[0] / det;
	scaledPlane[1] = plane[1] / det;
	scaledPlane[2] = plane[2] / det;
	scaledPlane[3] = plane[3] / det;
	sAxis[0] = texVecs[1][1] * scaledPlane[2] - texVecs[1][2] * scaledPlane[1];
	sAxis[1] = texVecs[1][2] * scaledPlane[0] - texVecs[1][0] * scaledPlane[2];
	sAxis[2] = texVecs[1][0] * scaledPlane[1] - texVecs[1][1] * scaledPlane[0];
	tAxis[0] = texVecs[0][2] * scaledPlane[1] - texVecs[0][1] * scaledPlane[2];
	tAxis[1] = texVecs[0][0] * scaledPlane[2] - texVecs[0][2] * scaledPlane[0];
	tAxis[2] = texVecs[0][1] * scaledPlane[0] - texVecs[0][0] * scaledPlane[1];
	origin[0] = (texVecs[0][1] * texVecs[1][2] - texVecs[0][2] * texVecs[1][1]) * scaledPlane[3];
	origin[1] = (texVecs[0][2] * texVecs[1][0] - texVecs[0][0] * texVecs[1][2]) * scaledPlane[3];
	origin[2] = (texVecs[0][0] * texVecs[1][1] - texVecs[0][1] * texVecs[1][0]) * scaledPlane[3];
	Vec3MadMad( origin, -texVecs[0][3], sAxis, -texVecs[1][3], tAxis, origin );
	Vec3Scale( sAxis, 1.0f / 1024.0f, sAxis );
	Vec3Scale( tAxis, 1.0f / 1024.0f, tAxis );
	return true;
}

bool WindingsSharePlane( const winding_t *a, const vec3_t normalA, float distA, const winding_t *b, const vec3_t normalB, float distB )
{
	unsigned int i;
	if ( Vec3Dot( normalA, normalB ) < 0.999f )
		return false;
	if ( fabs( distA-distB ) > 0.001f )
		return false;
	for ( i = 0; i < a->ptCount; ++i )
	{
		if ( Vec3Dot( a->pts[i], normalB ) - distB > 0.001f )
			return false;
	}
	for ( i = 0; i < b->ptCount; ++i )
	{
		if ( Vec3Dot( b->pts[i], normalA ) - distA > 0.001f )
			return false;
	}
	return true;
}
