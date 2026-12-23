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

#include "mathlib.h"

typedef struct
{
	unsigned int	ptCount;
	vec3_t	pts[12];		// variable sized
} winding_t;

#define	MAX_POINTS_ON_WINDING	1024

// you can define on_epsilon in the makefile as tighter
#ifndef	ON_EPSILON
#define	ON_EPSILON	0.1f
#endif

winding_t	*AllocWinding (unsigned int count);
vec_t	WindingArea (winding_t *w);
void	WindingCenter (winding_t *w, vec3_t center);
enum SideClassification ClipWindingEpsilonInPlace( const winding_t *in, const vec3_t normal, vec_t dist, vec_t epsilon, winding_t **front, winding_t **back );
enum SideClassification ClipWindingEpsilon( const winding_t *in, const vec3_t normal, vec_t dist, vec_t epsilon, winding_t **front, winding_t **back, int keepOn );
winding_t	*ChopWinding (winding_t *in, vec3_t normal, vec_t dist);
winding_t	*CopyWinding (const winding_t *w);
winding_t	*ReverseWinding (winding_t *w);
winding_t	*BaseWindingForPlane (vec3_t normal, vec_t dist);
void	CheckWinding (winding_t *w);
int WindingPlane( winding_t *w, vec4_t plane );
void	RemoveColinearPoints (winding_t *w);
int		WindingOnPlaneSide (winding_t *w, vec3_t normal, vec_t dist);
qboolean	PlaneFromPointList( int pointCount, const vec3_t *points, vec3_t normal, vec_t *dist );
void	FreeWinding (winding_t *w);
void	WindingBounds (winding_t *w, vec3_t mins, vec3_t maxs);
void	WindingDistanceBounds( winding_t *w, const vec3_t normal, vec_t dist, vec_t *minDist, vec_t *maxDist );

void	AddWindingToConvexHull( winding_t *w, winding_t **hull, vec3_t normal );

void	ChopWindingInPlace (winding_t **w, const vec3_t normal, vec_t dist, vec_t epsilon);
// frees the original if clipped

qboolean WindingIsOnPlane( winding_t *w, const vec3_t normal, vec_t dist, vec_t epsilon );
qboolean WindingEdgeSeparates( winding_t *w, winding_t *other, const vec3_t normal, vec_t epsilon );
qboolean CoplanarWindingsDisjoint( winding_t *a, winding_t *b, const vec3_t normal, vec_t epsilon );
qboolean WindingContainsWinding( winding_t *outer, winding_t *inner, const vec3_t normal, vec_t epsilon );

void pw(winding_t *w);

winding_t *WindingFromPoints( const vec3_t normal, const vec3_t *xyz, unsigned int xyzCount );
vec_t WindingLargestTriangle( const vec3_t *xyz, int pointCount, const vec3_t normal, int *i0, int *i1, int *i2 );

float WindingPlaneArea( winding_t *w, vec4_t plane );
qboolean WindingPlaneFromPoints( winding_t *w, vec4_t plane );
#ifdef __cplusplus
bool WindingIsConvex( const winding_t *w, const vec3_t normal );
bool WindingsSharePlane( const winding_t *a, const vec3_t normalA, float distA, const winding_t *b, const vec3_t normalB, float distB );
#endif

float WindingMaxPlaneDistance( const winding_t *w, const vec3_t normal, float dist );
void ProjectWindingTextureCoords( const winding_t *w, const vec4_t texVecs[2], vec2_t *coords );

winding_t *WindingForPlaneAndBounds( const vec4_t plane, const vec3_t mins, const vec3_t maxs );
winding_t *AxisAlignedWindingForBounds( const vec3_t mins, const vec3_t maxs, int x, int y, int z, float dist );
void ChopWindingToBounds( winding_t **w, const vec3_t mins, const vec3_t maxs, float epsilon );
float WindingMinimumWidth( const winding_t *w, const vec3_t normal );
bool InvertTextureProjection( const vec4_t plane, const vec4_t texVecs[2], vec3_t sAxis, vec3_t tAxis, vec3_t origin );
void Vec3MadMad( const vec3_t origin, float s, const vec3_t sAxis, float t, const vec3_t tAxis, vec3_t point );
