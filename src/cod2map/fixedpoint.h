/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#ifndef FIXEDPOINT_H
#define FIXEDPOINT_H

#include "../common/mathlib.h"

typedef int fixed_t;
typedef fixed_t fixedvec3_t[3];
typedef fixedvec3_t FixedBounds[2];

struct FixedWinding
{
	unsigned int ptCount;
	fixedvec3_t p[1];
};

FixedWinding *AllocFixedWinding( int ptCount );
void FreeFixedWinding( FixedWinding *fw );
FixedWinding *CopyFixedWinding( const FixedWinding *fw );
FixedWinding *WindingToFixed( const winding_t *w );
winding_t *FixedToWinding( const FixedWinding *fw );
void FixedWindingCenter( const FixedWinding *fw, fixedvec3_t center );
double FixedWindingMaxPlaneDistance( const FixedWinding *fw, const vec3_t normal, double dist );
void FixedWindingDistanceBounds( const FixedWinding *fw, const vec3_t normal, double dist, double bounds[2] );
bool FixedEdgePlane( const fixedvec3_t p0, const fixedvec3_t p1, const vec3_t normal, vec3_t planeNormal, double *planeDist );
bool FixedWindingEdgeSeparates( const FixedWinding *w, const FixedWinding *other, const vec3_t normal, double epsilon );
bool FixedWindingsDisjoint( const FixedWinding *a, const FixedWinding *b, const vec3_t normal, double epsilon );
bool FixedWindingEdgesContain( const FixedWinding *outer, const FixedWinding *inner, const vec3_t normal, double epsilon );
bool FixedWindingsAreEqual( const FixedWinding *a, const FixedWinding *b, const vec3_t normal, double epsilon );
void FixedWindingBounds( const FixedWinding *fw, FixedBounds bounds );
void AddFixedBounds( const FixedBounds in, FixedBounds bounds );
void ClearFixedBounds( FixedBounds bounds );
bool FixedBoundsContain( const FixedBounds inner, const FixedBounds outer, fixed_t epsilon );
bool FixedBoundsOverlap( const FixedBounds a, const FixedBounds b, fixed_t epsilon );
void ClipFixedWinding( const FixedWinding *in, const FixedWinding *original, const vec3_t planeNormal, double planeDist, double epsilon, FixedWinding **front, FixedWinding **back );
bool FixedWindingIsReversed( const FixedWinding *fw, const vec3_t normal );

/*
=============
FloatToFixed
=============
*/
inline fixed_t FloatToFixed( float value )
{
	return (fixed_t)floor( value * 16384.0f + 0.5f );
}

/*
=============
DoubleToFixed
=============
*/
inline fixed_t DoubleToFixed( double value )
{
	return (fixed_t)floor( value * 16384.0 + 0.5 );
}

/*
=============
FixedToFloat
=============
*/
inline float FixedToFloat( fixed_t value )
{
	return value * (1.0f / 16384.0f);
}

/*
=============
FloatVec3ToFixed
=============
*/
inline void FloatVec3ToFixed( const vec3_t in, fixedvec3_t out )
{
	out[0] = FloatToFixed( in[0] );
	out[1] = FloatToFixed( in[1] );
	out[2] = FloatToFixed( in[2] );
}

/*
=============
FixedVec3ToFloat
=============
*/
inline void FixedVec3ToFloat( const fixedvec3_t in, vec3_t out )
{
	out[0] = FixedToFloat( in[0] );
	out[1] = FixedToFloat( in[1] );
	out[2] = FixedToFloat( in[2] );
}

/*
=============
FixedVec3Copy
=============
*/
inline void FixedVec3Copy( const fixedvec3_t in, fixedvec3_t out )
{
	out[0] = in[0];
	out[1] = in[1];
	out[2] = in[2];
}

/*
=============
FixedVec3Sub
=============
*/
inline void FixedVec3Sub( const fixedvec3_t a, const fixedvec3_t b, fixedvec3_t out )
{
	out[0] = a[0] - b[0];
	out[1] = a[1] - b[1];
	out[2] = a[2] - b[2];
}

/*
=============
FixedPointPlaneDistance
=============
*/
inline double FixedPointPlaneDistance( const fixedvec3_t point, const vec3_t normal, double dist )
{
	double dot = 0;
	dot += (double)point[0] * normal[0];
	dot += (double)point[1] * normal[1];
	dot += (double)point[2] * normal[2];
	dot *= 1.0 / 16384.0;
	return dot - dist;
}

#endif
