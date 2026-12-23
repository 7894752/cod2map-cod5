#include "../common/cmdlib.h"
#include "../common/polylib.h"
#include "../src/universal/com_math.h"
#include <float.h>
#include <limits.h>
#include "fixedpoint.h"

/*
=============
AllocFixedWinding
=============
*/
FixedWinding *AllocFixedWinding( int ptCount )
{
	assertWithInt( ptCount >= 3, ptCount );
	FixedWinding *fw;
	unsigned int size;
	size = sizeof(fixedvec3_t) * ptCount + sizeof(unsigned int);
	fw = (FixedWinding *)malloc( size );
	if ( !fw )
		Error( "out of memory: FixedWinding\n" );
	return fw;
}

/*
=============
FreeFixedWinding
=============
*/
void FreeFixedWinding( FixedWinding *fw )
{
	free( fw );
}

/*
=============
CopyFixedWinding
=============
*/
FixedWinding *CopyFixedWinding( const FixedWinding *fw )
{
	assert( fw );
	FixedWinding *copy = AllocFixedWinding( fw->ptCount );
	memcpy( copy, fw, sizeof(fixedvec3_t) * fw->ptCount + sizeof(unsigned int) );
	return copy;
}

/*
=============
WindingToFixed
=============
*/
FixedWinding *WindingToFixed( const winding_t *w )
{
	assert( w );
	FixedWinding *fw = AllocFixedWinding( w->ptCount );
	fw->ptCount = w->ptCount;
	for ( unsigned int i = 0; i < fw->ptCount; ++i )
		FloatVec3ToFixed( w->pts[i], fw->p[i] );
	return fw;
}

/*
=============
FixedToWinding
=============
*/
winding_t *FixedToWinding( const FixedWinding *fw )
{
	assert( fw );
	winding_t *w = AllocWinding( fw->ptCount );
	w->ptCount = fw->ptCount;
	for ( unsigned int i = 0; i < w->ptCount; ++i )
		FixedVec3ToFloat( fw->p[i], w->pts[i] );
	return w;
}

/*
=============
FixedWindingCenter
=============
*/
void FixedWindingCenter( const FixedWinding *fw, fixedvec3_t center )
{
	unsigned int i;
	__int64 sum[3];
	sum[0] = fw->p[0][0];
	sum[1] = fw->p[0][1];
	sum[2] = fw->p[0][2];
	for ( i = 1; i < fw->ptCount; ++i )
	{
		sum[0] += fw->p[i][0];
		sum[1] += fw->p[i][1];
		sum[2] += fw->p[i][2];
	}
	center[0] = (sum[0] + sum[0] % fw->ptCount) / fw->ptCount;
	center[1] = (sum[1] + sum[1] % fw->ptCount) / fw->ptCount;
	center[2] = (sum[2] + sum[2] % fw->ptCount) / fw->ptCount;
}

/*
=============
FixedWindingMaxPlaneDistance
=============
*/
double FixedWindingMaxPlaneDistance( const FixedWinding *fw, const vec3_t normal, double dist )
{
	double maxDist = 0;
	double d;
	for ( unsigned int i = 0; i < fw->ptCount; ++i )
	{
		d = fabs( FixedPointPlaneDistance( fw->p[i], normal, dist ) );
		if ( maxDist < d )
			maxDist = d;
	}
	return maxDist;
}

/*
=============
FixedWindingDistanceBounds
=============
*/
void FixedWindingDistanceBounds( const FixedWinding *fw, const vec3_t normal, double dist, double bounds[2] )
{
	double curDist;
	unsigned int i;
	bounds[0] = DBL_MAX;
	bounds[1] = -DBL_MAX;
	for ( i = 0; i < fw->ptCount; i++ )
	{
		curDist = FixedPointPlaneDistance( fw->p[i], normal, dist );
		if ( bounds[0] > curDist )
			bounds[0] = curDist;
		if ( bounds[1] < curDist )
			bounds[1] = curDist;
	}
}

/*
=============
FixedEdgePlane
=============
*/
bool FixedEdgePlane( const fixedvec3_t p0, const fixedvec3_t p1, const vec3_t normal, vec3_t planeNormal, double *planeDist )
{
	fixedvec3_t edge;
	FixedVec3Sub( p1, p0, edge );
	double cross[3];
	cross[0] = edge[2] * normal[1] - edge[1] * normal[2];
	cross[1] = edge[0] * normal[2] - edge[2] * normal[0];
	cross[2] = edge[1] * normal[0] - edge[0] * normal[1];
	double lengthSq = cross[0] * cross[0] + cross[1] * cross[1] + cross[2] * cross[2];
	double invLength;
	bool valid = lengthSq != 0;
	if ( valid )
	{
		invLength = 1.0 / sqrt( lengthSq );
		planeNormal[0] = cross[0] * invLength;
		planeNormal[1] = cross[1] * invLength;
		planeNormal[2] = cross[2] * invLength;
	}
	else
	{
		planeNormal[0] = 0;
		planeNormal[1] = 0;
		planeNormal[2] = 0;
	}
	*planeDist = (p0[0] * planeNormal[0] + p0[1] * planeNormal[1] + p0[2] * planeNormal[2]) * (1.0 / 16384.0);
	return valid;
}

/*
=============
FixedWindingEdgeSeparates
=============
*/
bool FixedWindingEdgeSeparates( const FixedWinding *w, const FixedWinding *other, const vec3_t normal, double epsilon )
{
	unsigned int index;
	vec3_t planeNormal;
	double planeDist;
	double box[2];
	double maximumDepth;
	double smallEpsilon = epsilon * 0.01;
	for ( index = 0; index < w->ptCount; ++index )
	{
		FixedEdgePlane( w->p[index], w->p[(index + 1) % w->ptCount], normal, planeNormal, &planeDist );
		FixedWindingDistanceBounds( other, planeNormal, planeDist, box );
		if ( box[0] >= -smallEpsilon )
			return true;
		if ( box[0] > -epsilon && box[0] * -3.0 < box[1] )
		{
			maximumDepth = FixedWindingMaxPlaneDistance( w, planeNormal, planeDist );
			if ( maximumDepth * -0.25 <= box[0] )
				return true;
		}
	}
	return false;
}

/*
=============
FixedWindingsDisjoint
=============
*/
bool FixedWindingsDisjoint( const FixedWinding *a, const FixedWinding *b, const vec3_t normal, double epsilon )
{
	return FixedWindingEdgeSeparates( a, b, normal, epsilon ) || FixedWindingEdgeSeparates( b, a, normal, epsilon );
}

/*
=============
FixedWindingEdgesContain
=============
*/
bool FixedWindingEdgesContain( const FixedWinding *outer, const FixedWinding *inner, const vec3_t normal, double epsilon )
{
	unsigned int index;
	vec3_t planeNormal;
	double planeDist;
	double box[2];
	double maximumDepth;
	double smallEpsilon = epsilon * 0.01;
	for ( index = 0; index < outer->ptCount; ++index )
	{
		FixedEdgePlane( outer->p[index], outer->p[(index + 1) % outer->ptCount], normal, planeNormal, &planeDist );
		FixedWindingDistanceBounds( inner, planeNormal, planeDist, box );
		if ( box[1] <= smallEpsilon )
			return false;
		if ( box[1] < epsilon && box[1] * -3.0 > box[0] )
		{
			maximumDepth = FixedWindingMaxPlaneDistance( outer, planeNormal, planeDist );
			if ( maximumDepth * 0.25 > box[1] )
				return false;
		}
	}
	return true;
}

/*
=============
FixedWindingsAreEqual
=============
*/
bool FixedWindingsAreEqual( const FixedWinding *a, const FixedWinding *b, const vec3_t normal, double epsilon )
{
	return FixedWindingEdgesContain( a, b, normal, epsilon ) && FixedWindingEdgesContain( b, a, normal, epsilon );
}

/*
=============
FixedWindingBounds
=============
*/
void FixedWindingBounds( const FixedWinding *fw, FixedBounds bounds )
{
	unsigned int i;
	unsigned int axis;
	const fixed_t *position;
	assert( fw );
	assertWithInt( fw->ptCount > 0, fw->ptCount );
	FixedVec3Copy( fw->p[0], bounds[0] );
	FixedVec3Copy( fw->p[0], bounds[1] );
	for ( i = 1; i < fw->ptCount; ++i )
	{
		position = fw->p[i];
		for ( axis = 0; axis < 3; ++axis )
		{
			if ( bounds[0][axis] > position[axis] )
				bounds[0][axis] = position[axis];
			else if ( bounds[1][axis] < position[axis] )
				bounds[1][axis] = position[axis];
		}
	}
}

/*
=============
AddFixedBounds
=============
*/
void AddFixedBounds( const FixedBounds in, FixedBounds bounds )
{
	if ( bounds[0][0] > in[0][0] ) bounds[0][0] = in[0][0];
	if ( bounds[1][0] < in[1][0] ) bounds[1][0] = in[1][0];
	if ( bounds[0][1] > in[0][1] ) bounds[0][1] = in[0][1];
	if ( bounds[1][1] < in[1][1] ) bounds[1][1] = in[1][1];
	if ( bounds[0][2] > in[0][2] ) bounds[0][2] = in[0][2];
	if ( bounds[1][2] < in[1][2] ) bounds[1][2] = in[1][2];
}

/*
=============
ClearFixedBounds
=============
*/
void ClearFixedBounds( FixedBounds bounds )
{
	bounds[0][0] = INT_MAX;
	bounds[0][1] = INT_MAX;
	bounds[0][2] = INT_MAX;
	bounds[1][0] = INT_MIN;
	bounds[1][1] = INT_MIN;
	bounds[1][2] = INT_MIN;
}

/*
=============
FixedBoundsContain
=============
*/
bool FixedBoundsContain( const FixedBounds inner, const FixedBounds outer, fixed_t epsilon )
{
	if ( inner[0][0] < outer[0][0] + epsilon || outer[0][0] + epsilon < outer[0][0] ) return false;
	if ( inner[1][0] > outer[1][0] - epsilon || outer[1][0] - epsilon > outer[1][0] ) return false;
	if ( inner[0][1] < outer[0][1] + epsilon || outer[0][1] + epsilon < outer[0][1] ) return false;
	if ( inner[1][1] > outer[1][1] - epsilon || outer[1][1] - epsilon > outer[1][1] ) return false;
	if ( inner[0][2] < outer[0][2] + epsilon || outer[0][2] + epsilon < outer[0][2] ) return false;
	if ( inner[1][2] > outer[1][2] - epsilon || outer[1][2] - epsilon > outer[1][2] ) return false;
	return true;
}

/*
=============
FixedBoundsOverlap
=============
*/
bool FixedBoundsOverlap( const FixedBounds a, const FixedBounds b, fixed_t epsilon )
{
	if ( a[0][0] > b[1][0] + epsilon && b[1][0] + epsilon > b[1][0] ) return false;
	if ( b[0][0] > a[1][0] + epsilon && a[1][0] + epsilon > a[1][0] ) return false;
	if ( a[0][1] > b[1][1] + epsilon && b[1][1] + epsilon > b[1][1] ) return false;
	if ( b[0][1] > a[1][1] + epsilon && a[1][1] + epsilon > a[1][1] ) return false;
	if ( a[0][2] > b[1][2] + epsilon && b[1][2] + epsilon > b[1][2] ) return false;
	if ( b[0][2] > a[1][2] + epsilon && a[1][2] + epsilon > a[1][2] ) return false;
	return true;
}

/*
=============
FixedLerp
=============
*/
fixed_t FixedLerp( fixed_t p0, fixed_t p1, double d0, double d1 )
{
	double value = (p0 * d1 - p1 * d0) / (d1 - d0);
	return (fixed_t)floor( value + 0.5 );
}

/*
=============
ClipFixedWinding
=============
*/
void ClipFixedWinding( const FixedWinding *in, const FixedWinding *original, const vec3_t planeNormal, double planeDist, double epsilon, FixedWinding **front, FixedWinding **back )
{
	assert( in );
	assert( planeNormal );
	assert( Vec3LengthSq( planeNormal ) > 0 );
	assert( front );
	assert( back );
	*front = NULL;
	*back = NULL;
	double minEpsilon = epsilon * 0.01;
	double d[2];
	FixedWindingDistanceBounds( in, planeNormal, planeDist, d );
	if ( d[1] <= minEpsilon )
	{
		*back = CopyFixedWinding( in );
		return;
	}
	if ( d[0] >= -minEpsilon )
	{
		*front = CopyFixedWinding( in );
		return;
	}
	double maxDepth;
	double step;
	if ( d[1] < epsilon && d[1] * -3.0 > d[0] )
	{
		maxDepth = FixedWindingMaxPlaneDistance( original, planeNormal, planeDist );
		step = maxDepth * 0.25;
		if ( d[1] <= step )
		{
			*back = CopyFixedWinding( in );
			return;
		}
		if ( epsilon > step ) epsilon = step;
	}
	if ( d[0] > -epsilon && d[0] * -3.0 < d[1] )
	{
		maxDepth = FixedWindingMaxPlaneDistance( original, planeNormal, planeDist );
		step = maxDepth * 0.25;
		if ( d[0] >= -step )
		{
			*front = CopyFixedWinding( in );
			return;
		}
		if ( epsilon > step ) epsilon = step;
	}
	step = (d[1] - d[0]) * 0.125;
	if ( epsilon > step ) epsilon = step;
	double dists[MAX_POINTS_ON_WINDING + 4];
	SideClassification sides[MAX_POINTS_ON_WINDING + 4];
	int counts[SIDE_CROSS + 1];
	counts[SIDE_FRONT] = 0;
	counts[SIDE_BACK] = 0;
	counts[SIDE_ON] = 0;
	unsigned int ptIndex, axis;
	for ( ptIndex = 0; ptIndex < in->ptCount; ++ptIndex )
	{
		dists[ptIndex] = FixedPointPlaneDistance( in->p[ptIndex], planeNormal, planeDist );
		if ( dists[ptIndex] >= epsilon ) sides[ptIndex] = SIDE_FRONT;
		else if ( dists[ptIndex] <= -epsilon ) sides[ptIndex] = SIDE_BACK;
		else sides[ptIndex] = SIDE_ON;
		++counts[sides[ptIndex]];
	}
	sides[ptIndex] = sides[0];
	dists[ptIndex] = dists[0];
	assert( counts[SIDE_FRONT] );
	assert( counts[SIDE_BACK] );
	const fixed_t *p0;
	const fixed_t *p1;
	fixedvec3_t mid;
	FixedWinding *f;
	FixedWinding *b;
	bool exactAxialPlane = true;
	int axialPlaneAxis = -1;
	fixed_t axialDist = 0;
	for ( axis = 0; axis < 3; ++axis )
	{
		if ( planeNormal[axis] == 1 )
		{
			axialPlaneAxis = axis;
			axialDist = DoubleToFixed( planeDist );
		}
		else if ( planeNormal[axis] == -1 )
		{
			axialPlaneAxis = axis;
			axialDist = DoubleToFixed( -planeDist );
		}
		else if ( planeNormal[axis] != 0 )
		{
			exactAxialPlane = false;
			break;
		}
	}
	assertWithInt( !exactAxialPlane || (axialPlaneAxis >= 0 && axialPlaneAxis < 3), axialPlaneAxis );
	unsigned int maxPts = in->ptCount + 4;
	f = AllocFixedWinding( maxPts );
	b = AllocFixedWinding( maxPts );
	f->ptCount = 0;
	b->ptCount = 0;
	for ( ptIndex = 0; ptIndex < in->ptCount; ++ptIndex )
	{
		p0 = in->p[ptIndex];
		if ( sides[ptIndex] == SIDE_ON )
		{
			FixedVec3Copy( p0, f->p[f->ptCount] );
			FixedVec3Copy( p0, b->p[b->ptCount] );
			++f->ptCount;
			++b->ptCount;
			continue;
		}
		if ( sides[ptIndex] == SIDE_FRONT )
		{
			FixedVec3Copy( p0, f->p[f->ptCount] );
			++f->ptCount;
		}
		if ( sides[ptIndex] == SIDE_BACK )
		{
			FixedVec3Copy( p0, b->p[b->ptCount] );
			++b->ptCount;
		}
		if ( sides[ptIndex+1] == SIDE_ON || sides[ptIndex+1] == sides[ptIndex] ) continue;
		p1 = in->p[(ptIndex+1) % in->ptCount];
		for ( axis = 0; axis < 3; ++axis )
			mid[axis] = FixedLerp( p0[axis], p1[axis], dists[ptIndex], dists[ptIndex+1] );
		if ( exactAxialPlane ) mid[axialPlaneAxis] = axialDist;
		FixedVec3Copy( mid, f->p[f->ptCount] );
		FixedVec3Copy( mid, b->p[b->ptCount] );
		++f->ptCount;
		++b->ptCount;
	}
	assertMsg( f->ptCount <= maxPts, "%i, %i", f->ptCount, maxPts );
	assertMsg( b->ptCount <= maxPts, "%i, %i", b->ptCount, maxPts );
	assertWithInt( f->ptCount <= 1024, f->ptCount );
	assertWithInt( b->ptCount <= 1024, b->ptCount );
	*front = f;
	*back = b;
}

static void FixedTriangleCross( const fixedvec3_t p0, const fixedvec3_t p1, const fixedvec3_t p2, vec3_t cross );

/*
=============
FixedWindingIsReversed
=============
*/
bool FixedWindingIsReversed( const FixedWinding *fw, const vec3_t normal )
{
	unsigned int i;
	vec3_t dir;
	float area = 0;
	for ( i = 2; i < fw->ptCount; ++i )
	{
		FixedTriangleCross( fw->p[i-2], fw->p[i-1], fw->p[i], dir );
		area += Vec3Dot( dir, normal );
	}
	return area < 0;
}

/*
=============
FixedTriangleCross
=============
*/
static void FixedTriangleCross( const fixedvec3_t p0, const fixedvec3_t p1, const fixedvec3_t p2, vec3_t cross )
{
	fixedvec3_t edge[2];
	vec3_t dir[2];
	FixedVec3Sub( p1, p0, edge[0] );
	FixedVec3Sub( p2, p0, edge[1] );
	FixedVec3ToFloat( edge[0], dir[0] );
	FixedVec3ToFloat( edge[1], dir[1] );
	Vec3Cross( dir[1], dir[0], cross );
}
