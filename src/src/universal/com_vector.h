/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef COM_VECTOR_H
#define COM_VECTOR_H

#include "q_shared.h"
#include "assertive.h"

inline float I_fabs( float val );
inline float I_sqrt( float val );
inline float I_fsel( float comparand, float valGE, float valLT );

/*
=============
Vec2Clear
=============
*/
__inline void Vec2Clear( vec2_t v )
{
	v[0] = 0.0f;
	v[1] = 0.0f;
}

__inline void Vec2Set( vec2_t v, float x, float y )
{
	v[0] = x;
	v[1] = y;
}

__inline void Vec2Copy( const vec2_t from, vec2_t to )
{
	to[0] = from[0];
	to[1] = from[1];
}

/*
=============
Vec2Negate
=============
*/
inline void Vec2Negate( const float from[2], float to[2] )
{
	to[0] = -from[0];
	to[1] = -from[1];
}

/*
=============
Vec2Add
=============
*/
inline void Vec2Add( const vec2_t a, const vec2_t b, vec2_t sum )
{
	sum[0] = a[0] + b[0];
	sum[1] = a[1] + b[1];
}

/*
=============
Vec2Sub
=============
*/
inline void Vec2Sub( const float a[2], const float b[2], float diff[2] )
{
	diff[0] = a[0] - b[0];
	diff[1] = a[1] - b[1];
}

__inline void Vec2Scale( const vec2_t v, float scale, vec2_t result )
{
	result[0] = scale * v[0];
	result[1] = scale * v[1];
}

inline void Vec2Mad( const float start[2], float scale, const float dir[2], float result[2] )
{
	result[0] = start[0] + scale * dir[0];
	result[1] = start[1] + scale * dir[1];
}

/*
=============
Vec2Dot
=============
*/
inline float Vec2Dot( const float a[2], const float b[2] )
{
	return a[0] * b[0] + a[1] * b[1];
}

/*
=============
Vec2Compare
=============
*/
inline int Vec2Compare( const vec2_t a, const vec2_t b )
{
	return a[0] == b[0] && a[1] == b[1];
}

__inline float Vec2LengthSq( const vec2_t v )
{
	return v[0] * v[0] + v[1] * v[1];
}

__inline float Vec2Length( const vec2_t v )
{
	return I_sqrt( v[0] * v[0] + v[1] * v[1] );
}

__inline void Vec3Clear( vec3_t v )
{
	v[0] = 0.0f;
	v[1] = 0.0f;
	v[2] = 0.0f;
}

inline void Vec3Set( float v[3], float x, float y, float z )
{
	v[0] = x;
	v[1] = y;
	v[2] = z;
}

__inline void Vec3Copy( const vec3_t from, vec3_t to )
{
	to[0] = from[0];
	to[1] = from[1];
	to[2] = from[2];
}

__inline void Vec3Negate( const vec3_t from, vec3_t to )
{
	to[0] = -from[0];
	to[1] = -from[1];
	to[2] = -from[2];
}

__inline void Vec3Add( const vec3_t a, const vec3_t b, vec3_t sum )
{
	sum[0] = a[0] + b[0];
	sum[1] = a[1] + b[1];
	sum[2] = a[2] + b[2];
}

/*
=============
Vec3Sub
=============
*/
inline void Vec3Sub( const float a[3], const float b[3], float diff[3] )
{
	diff[0] = a[0] - b[0];
	diff[1] = a[1] - b[1];
	diff[2] = a[2] - b[2];
}

/*
=============
Vec3Avg
=============
*/
__inline void Vec3Avg( const vec3_t a, const vec3_t b, vec3_t avg )
{
	avg[0] = (a[0] + b[0]) * 0.5f;
	avg[1] = (a[1] + b[1]) * 0.5f;
	avg[2] = (a[2] + b[2]) * 0.5f;
}

/*
=============
Vec3Lerp
=============
*/
__inline void Vec3Lerp( const vec3_t start, const vec3_t end, float fraction, vec3_t result )
{
	result[0] = start[0] + fraction * (end[0] - start[0]);
	result[1] = start[1] + fraction * (end[1] - start[1]);
	result[2] = start[2] + fraction * (end[2] - start[2]);
}

__inline void Vec3Scale( const vec3_t v, float scale, vec3_t result )
{
	result[0] = scale * v[0];
	result[1] = scale * v[1];
	result[2] = scale * v[2];
}

__inline void Vec3Mul( const vec3_t a, const vec3_t b, vec3_t product )
{
	product[0] = a[0] * b[0];
	product[1] = a[1] * b[1];
	product[2] = a[2] * b[2];
}

__inline void Vec3Mad( const vec3_t start, float scale, const vec3_t dir, vec3_t result )
{
	result[0] = start[0] + scale * dir[0];
	result[1] = start[1] + scale * dir[1];
	result[2] = start[2] + scale * dir[2];
}

__inline void Vec3ScaleMad( float scale0, const vec3_t dir0, float scale1, const vec3_t dir1, vec3_t result )
{
	result[0] = scale0 * dir0[0] + scale1 * dir1[0];
	result[1] = scale0 * dir0[1] + scale1 * dir1[1];
	result[2] = scale0 * dir0[2] + scale1 * dir1[2];
}

__inline void Vec3MadMad( const vec3_t start, float scale0, const vec3_t dir0, float scale1, const vec3_t dir1, vec3_t result )
{
	result[0] = start[0] + scale0 * dir0[0] + scale1 * dir1[0];
	result[1] = start[1] + scale0 * dir0[1] + scale1 * dir1[1];
	result[2] = start[2] + scale0 * dir0[2] + scale1 * dir1[2];
}

/*
=============
Vec3Dot
=============
*/
inline float Vec3Dot( const float a[3], const float b[3] )
{
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

inline int Vec3Compare( const vec3_t a, const vec3_t b )
{
	return a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
}

__inline float Vec3LengthSq( const vec3_t v )
{
	return v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
}

__inline float Vec3Length( const vec3_t v )
{
	return I_sqrt( v[0] * v[0] + v[1] * v[1] + v[2] * v[2] );
}

__inline int Vec3IsNormalized( const vec3_t v )
{
	return I_fabs( Vec3LengthSq( v ) - 1.0f ) < 0.002f;
}

int VecNCompareCustomEpsilon( const float *v0, const float *v1, float epsilon, int coordCount );

__inline const int Vec3CompareEpsilon( const vec3_t v0, const vec3_t v1 )
{
	return VecNCompareCustomEpsilon( v0, v1, 0.001f, 3 );
}

__inline int Vec3CompareCustomEpsilon( const vec3_t v0, const vec3_t v1, float epsilon )
{
	return VecNCompareCustomEpsilon( v0, v1, epsilon, 3 );
}

__inline float Vec3Distance( const vec3_t p1, const vec3_t p2 ) {
	vec3_t delta;

	Vec3Sub( p2, p1, delta );
	return Vec3Length( delta );
}

__inline float Vec3DistanceSq( const vec3_t p1, const vec3_t p2 ) {
	vec3_t delta;

	Vec3Sub( p2, p1, delta );
	return Vec3LengthSq( delta );
}

__inline void Vec3CrossWithUp( const vec3_t v, vec3_t out ) {
	Vec3Set( out, v[1], -v[0], 0 );
}

__inline void Vec3Cross( const vec3_t v0, const vec3_t v1, vec3_t cross ) {
	assert( v0 != cross );
	assert( v1 != cross );
	cross[0] = v0[1]*v1[2] - v0[2]*v1[1];
	cross[1] = v0[2]*v1[0] - v0[0]*v1[2];
	cross[2] = v0[0]*v1[1] - v0[1]*v1[0];
}

__inline float Vec3Normalize( vec3_t v )
{
	float length;
	float ilength;
	float safeLength;

	length = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
	length = I_sqrt( length );
	safeLength = I_fsel( -length, 1.0f, length );
	ilength = 1.0f / safeLength;
	v[0] *= ilength;
	v[1] *= ilength;
	v[2] *= ilength;
	return length;
}

/*
=============
Vec4Clear
=============
*/
__inline void Vec4Clear( vec4_t v )
{
	v[0] = 0.0f;
	v[1] = 0.0f;
	v[2] = 0.0f;
	v[3] = 0.0f;
}

/*
=============
Vec4Set
=============
*/
__inline void Vec4Set( vec4_t v, float x, float y, float z, float w )
{
	v[0] = x;
	v[1] = y;
	v[2] = z;
	v[3] = w;
}

/*
=============
Vec4SetFromVec3
=============
*/
__inline void Vec4SetFromVec3( vec4_t v, const vec3_t xyz, float w )
{
	v[0] = xyz[0];
	v[1] = xyz[1];
	v[2] = xyz[2];
	v[3] = w;
}

/*
=============
Vec4Copy
=============
*/
__inline void Vec4Copy( const vec4_t from, vec4_t to )
{
	to[0] = from[0];
	to[1] = from[1];
	to[2] = from[2];
	to[3] = from[3];
}

inline void Vec4Negate( const float from[4], float to[4] )
{
	to[0] = -from[0];
	to[1] = -from[1];
	to[2] = -from[2];
	to[3] = -from[3];
}

inline void Vec4Lerp( const float from[4], const float to[4], float frac, float result[4] )
{
	result[0] = from[0] + frac * (to[0] - from[0]);
	result[1] = from[1] + frac * (to[1] - from[1]);
	result[2] = from[2] + frac * (to[2] - from[2]);
	result[3] = from[3] + frac * (to[3] - from[3]);
}

__inline void Vec4Add( const vec4_t a, const vec4_t b, vec4_t sum )
{
	sum[0] = a[0] + b[0];
	sum[1] = a[1] + b[1];
	sum[2] = a[2] + b[2];
	sum[3] = a[3] + b[3];
}

__inline void Vec4Sub( const vec4_t a, const vec4_t b, vec4_t diff )
{
	diff[0] = a[0] - b[0];
	diff[1] = a[1] - b[1];
	diff[2] = a[2] - b[2];
	diff[3] = a[3] - b[3];
}

__inline void Vec4Scale( const vec4_t v, float scale, vec4_t result )
{
	result[0] = scale * v[0];
	result[1] = scale * v[1];
	result[2] = scale * v[2];
	result[3] = scale * v[3];
}

__inline float Vec4Dot( const vec4_t a, const vec4_t b )
{
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
}

/*
=============
Vec4Compare
=============
*/
inline int Vec4Compare( const vec4_t a, const vec4_t b )
{
	return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
}

__inline float Vec4LengthSq( const vec4_t v )
{
	return v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3];
}

__inline int Vec4IsNormalized( const vec4_t v )
{
	return I_fabs( Vec4LengthSq( v ) - 1.0f ) < 0.002f;
}

/*
=============
Vec2CompareCustomEpsilon
=============
*/
__inline int Vec2CompareCustomEpsilon( const vec2_t v0, const vec2_t v1, float epsilon )
{
	return VecNCompareCustomEpsilon( v0, v1, epsilon, 2 );
}

/*
=============
Vec4CompareCustomEpsilon
=============
*/
__inline int Vec4CompareCustomEpsilon( const vec4_t v0, const vec4_t v1, float epsilon )
{
	return VecNCompareCustomEpsilon( v0, v1, epsilon, 4 );
}

__inline void Vec3Min( const vec3_t a, const vec3_t b, vec3_t min )
{
	min[0] = a[0] < b[0] ? a[0] : b[0];
	min[1] = a[1] < b[1] ? a[1] : b[1];
	min[2] = a[2] < b[2] ? a[2] : b[2];
}

__inline void Vec3Max( const vec3_t a, const vec3_t b, vec3_t max )
{
	max[0] = a[0] > b[0] ? a[0] : b[0];
	max[1] = a[1] > b[1] ? a[1] : b[1];
	max[2] = a[2] > b[2] ? a[2] : b[2];
}

// Vector4 constants (defined in bg_weapons.cpp).
union float4
{
	float v[4];
	unsigned int u[4];
};
typedef unsigned int uint4[4];

extern const float4 g_fltMin;
extern const float4 g_zero;
extern const float4 g_unit;
extern const float4 g_one;
extern const float4 g_oneHalf;
extern const float4 g_2xunit;
extern const float4 g_sqrtHalf;
extern const float4 g_pi;
extern const float4 g_2pi;
extern const float4 g_degreeToRadian;
extern const float4 g_negativeZero;
extern const float4 g_inc;
extern const float4 g_NANW;
extern const float4 g_swizzleXYZW;
extern const float4 g_swizzleYXZW;
extern const float4 g_swizzleXZYW;
extern const float4 g_swizzleYXWZ;
extern const float4 g_swizzleXAZC;
extern const float4 g_swizzleYBWD;
extern const float4 g_swizzleXYAB;
extern const float4 g_swizzleZWCD;
extern const float4 g_swizzleXYZA;
extern const float4 g_swizzleYZXW;
extern const float4 g_swizzleZXYW;
extern const float4 g_swizzleWABW;
extern const float4 g_swizzleZWAW;
extern const float4 g_swizzleYZWA;
extern const float4 g_swizzleXXXX;
extern const float4 g_swizzleYYYY;
extern const float4 g_swizzleZZZZ;
extern const float4 g_swizzleWWWW;
extern const float4 g_swizzleXYZZ;
extern const float4 g_selectX;
extern const float4 g_selectY;
extern const float4 g_selectZ;
extern const float4 g_selectW;
extern const float4 g_keepYZW;
extern const float4 g_keepXZW;
extern const float4 g_keepXYW;
extern const float4 g_keepXYZ;
extern const float4 g_keepXY;
extern const float4 g_keepZW;
extern const float4 g_keepXZ;
extern const float4 g_keepX;
extern const float4 g_keepY;
extern const float4 g_keepZ;

#endif
