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

#include "qbsp.h"
#include "../common/brush_edges.h"
#include <float.h>
#include "../src/universal/q_shared.h"
#include "../src/universal/assertive.h"

extern int	brushMethod;

winding_t *WindingFromPoints( const vec3_t normal, const vec3_t *xyz, unsigned int xyzCount );

vec_t	WindingLargestTriangle( winding_t *w, const vec3_t normal, int *index0, int *index1, int *index2 );
void	CheckWindingPlane( winding_t *w, vec3_t normal, vec_t dist );

int		c_nodes;

int		c_brushSidesRemoved;	// Counts removed brush sides.

// if a brush just barely pokes onto the other side,
// let it slide by without chopping
#define	PLANESIDE_EPSILON	0.001
#define	EDGE_LENGTH	0.2
//0.1

#define	MAX_BRUSH_POINTS		0x10000
#define	MAX_COLLISION_SIDES		256
#define	FIRST_NON_BBOX_SIDE		6

enum { MASK_ADJACENCY = 0x0280e491 };

typedef struct
{
	vec3_t			xyz;
	unsigned int	frontCount;
	unsigned int	frontBits[MAX_COLLISION_SIDES / 32];
	unsigned int	backBits[MAX_COLLISION_SIDES / 32];
} capsulePoint_t;

typedef int (*brushPointCallback_t)( bspbrush_t *brush, side_t *sides, int sideCount, float capsuleRadius, float capsuleOffsetZ, const int *planenums, qboolean skipBevels, const vec3_t xyz, int pointCount );

static union
{
	SimplePlaneIntersection	brush[MAX_BRUSH_POINTS];
	capsulePoint_t	capsule[MAX_BRUSH_POINTS];
} brushPoints;

/*
================
CountBrushList
================
*/
int	CountBrushList (bspbrush_t *brushes)
{
	int	c;

	c = 0;
	for ( ; brushes ; brushes = brushes->next)
	{
		if ( brushes->noBspOutput || brushes->original->noBspOutput )
			continue;
		c++;
	}
	return c;
}

/*
================
AllocBrush
================
*/
bspbrush_t *AllocBrush (int numsides)
{
	bspbrush_t	*bb;
	int			cc;

	cc = (int)&(((bspbrush_t *)0)->sides[numsides]);
	bb = (bspbrush_t *)malloc(cc);
	memset (bb, 0, cc);
	bb->cullgroup = -1;

	return bb;
}

/*
================
FreeBrushInternals
================
*/
void FreeBrushInternals( bspbrush_t *brush )
{
	int i;

	for ( i = 0; i < brush->sideCount; ++i )
	{
		if ( brush->sides[i].winding )
		{
			FreeWinding( brush->sides[i].winding );
			brush->sides[i].winding = NULL;
		}
		if ( brush->sides[i].adjacencyWinding )
		{
			FreeAdjacencyWinding( brush->sides[i].adjacencyWinding );
			brush->sides[i].adjacencyWinding = NULL;
		}
	}
	if ( brush->collisionSides != brush->sides )
	{
		free( brush->collisionSides );
		brush->collisionSides = NULL;
	}
}

/*
================
FreeBrush
================
*/
void FreeBrush( bspbrush_t *brushes )
{
	FreeBrushInternals( brushes );
	free( brushes );
}

/*
================
FreeBrushList
================
*/
void FreeBrushList (bspbrush_t *brushes)
{
	bspbrush_t	*next;

	for ( ; brushes ; brushes = next)
	{
		next = brushes->next;

		FreeBrush (brushes);
	}
}

/*
==================
CopyBrush

Duplicates the brush, the sides, and the windings
==================
*/
bspbrush_t *CopyBrush (bspbrush_t *brush)
{
	bspbrush_t *newbrush;
	int			size;
	int			iter;

	assert( brush->collisionSideCount == 0 );
	assert( brush->collisionSides == NULL );

	size = (int)&(((bspbrush_t *)0)->sides[brush->sideCount]);

	newbrush = AllocBrush (brush->sideCount);
	memcpy (newbrush, brush, size);

	for (iter=0 ; iter<brush->sideCount ; iter++)
	{
		if (brush->sides[iter].winding)
			newbrush->sides[iter].winding = CopyWinding (brush->sides[iter].winding);
		if ( brush->sides[iter].adjacencyWinding )
			newbrush->sides[iter].adjacencyWinding = CopyAdjacencyWinding( brush->sides[iter].adjacencyWinding );
	}

	return newbrush;
}

/*
==================
CopyBrushCollisionSides

Duplicates the brush with its collision sides as the sides
==================
*/
bspbrush_t *CopyBrushCollisionSides( bspbrush_t *brush )
{
	bspbrush_t *newbrush;
	int size;
	int			iter;

	assert( brush->collisionSideCount != 0 );
	assert( brush->collisionSides != NULL );

	size = (int)&(((bspbrush_t *)0)->sides[brush->collisionSideCount]);
	newbrush = AllocBrush( brush->collisionSideCount );
	memcpy( newbrush, brush, offsetof( bspbrush_t, sides ) );

	for ( iter = 0 ; iter < brush->collisionSideCount ; iter++ )
	{
		newbrush->sides[iter] = brush->collisionSides[iter];
		if ( brush->collisionSides[iter].winding )
			newbrush->sides[iter].winding = CopyWinding( brush->collisionSides[iter].winding );
		if ( brush->sides[iter].adjacencyWinding )
			newbrush->sides[iter].adjacencyWinding = CopyAdjacencyWinding( brush->sides[iter].adjacencyWinding );
	}
	newbrush->sideCount = brush->collisionSideCount;

	return newbrush;
}

/*
==================
BoundBrush

Sets the mins/maxs based on the windings
returns false if the brush doesn't enclose a valid volume
==================
*/
qboolean BoundBrush (bspbrush_t *brush)
{
	unsigned int	i;
	int			j;
	unsigned int	axis;
	winding_t	*w;

	ClearBounds (brush->mins, brush->maxs);
	for (i=0 ; i<brush->sideCount ; i++)
	{
		w = brush->sides[i].winding;
		if (!w)
			continue;
		for (j=0 ; j<w->ptCount ; j++)
			AddPointToBounds (w->pts[j], brush->mins, brush->maxs);
	}

	for (axis=0 ; axis<3 ; axis++) {
		if (brush->mins[axis] < MIN_WORLD_COORD || brush->maxs[axis] > MAX_WORLD_COORD
			|| brush->mins[axis] >= brush->maxs[axis] ) {
			return qfalse;
		}
	}

	return qtrue;
}

/*
==================
ExpandPlaneForCapsule
==================
*/
static void ExpandPlaneForCapsule( const plane_t *plane, float capsuleRadius, float capsuleOffsetZ, vec4_t expanded )
{
	Vec3Copy( plane->normal, expanded );
	expanded[3] = plane->dist + capsuleRadius + I_fabs( plane->normal[2] * capsuleOffsetZ );
}

/*
==================
AddBrushPoint
==================
*/
static int AddBrushPoint( bspbrush_t *brush, side_t *sides, int sideCount, float capsuleRadius, float capsuleOffsetZ, const int *planenums, qboolean skipBevels, const vec3_t xyz, int pointCount )
{
	int			i;
	int			planeIdx;
	plane_t		*bevelPlane;
	float		dist;

	for ( i = 0; i < sideCount; i++ )
	{
		if ( skipBevels && sides[i].bevel )
			continue;
		planeIdx = sides[i].planenum;
		if ( planeIdx == planenums[0] || planeIdx == planenums[1] || planeIdx == planenums[2] )
			continue;
		bevelPlane = &mapplanes[planeIdx];
		dist = Vec3Dot( bevelPlane->normal, xyz ) - bevelPlane->dist;
		if ( dist > 0.1f )
			return pointCount;
	}

	if ( pointCount == MAX_BRUSH_POINTS )
		Error( "More than %i pts from plane intersections on %i-sided brush\n", pointCount, sideCount );
	Vec3Copy( xyz, brushPoints.brush[pointCount].xyz );
	brushPoints.brush[pointCount].planeIndex[0] = planenums[0];
	brushPoints.brush[pointCount].planeIndex[1] = planenums[1];
	brushPoints.brush[pointCount].planeIndex[2] = planenums[2];
	return pointCount + 1;
}

/*
==================
FindCapsulePoint
==================
*/
static int FindCapsulePoint( const vec3_t xyz, const capsulePoint_t *points, int pointCount )
{
	int		pointIndex;

	for ( pointIndex = 0; pointIndex < pointCount; pointIndex++ )
	{
		if ( Vec3CompareEpsilon( xyz, points[pointIndex].xyz ) )
			break;
	}
	return pointIndex;
}

/*
==================
AddCapsulePoint
==================
*/
static int AddCapsulePoint( bspbrush_t *brush, side_t *sides, int sideCount, float capsuleRadius, float capsuleOffsetZ, const int *planenums, qboolean skipBevels, const vec3_t xyz, int pointCount )
{
	float			margin, expandZValue;
	int				ptIndex;
	capsulePoint_t	*pt;
	unsigned int	sideIndex;
	int				planeNumIdx;
	plane_t			*sidePlane;
	int				arrayIndex;
	unsigned int	bitMask;
	vec4_t			expanded;
	float			dist;

	if ( pointCount == MAX_BRUSH_POINTS )
		Error( "More than %i pts from plane intersections on %i-sided brush\n", pointCount, brush->sideCount );

	margin = capsuleRadius + 0.1f;
	expandZValue = capsuleRadius + 0.1f + capsuleOffsetZ;
	double minX = brush->mins[0] - margin;
	double maxX = brush->maxs[0] + margin;
	if ( xyz[0] < minX || xyz[0] > maxX )
		return pointCount;
	double minY = brush->mins[1] - margin;
	double maxY = brush->maxs[1] + margin;
	if ( xyz[1] < minY || xyz[1] > maxY )
		return pointCount;
	double minZ = brush->mins[2] - expandZValue;
	double maxZ = brush->maxs[2] + expandZValue;
	if ( xyz[2] < minZ || xyz[2] > maxZ )
		return pointCount;

	ptIndex = FindCapsulePoint( xyz, brushPoints.capsule, pointCount );
	pt = &brushPoints.capsule[ptIndex];
	if ( ptIndex < pointCount )
		return pointCount;

	pointCount++;
	memset( pt, 0, sizeof( *pt ) );
	Vec3Copy( xyz, pt->xyz );

	arrayIndex = 0;
	bitMask = 1;
	for ( sideIndex = 0; sideIndex < brush->sideCount; sideIndex++ )
	{
		planeNumIdx = brush->sides[sideIndex].planenum;
		if ( planeNumIdx != planenums[0] && planeNumIdx != planenums[1] && planeNumIdx != planenums[2] )
		{
			sidePlane = &mapplanes[planeNumIdx];
			ExpandPlaneForCapsule( sidePlane, capsuleRadius, capsuleOffsetZ, expanded );
			dist = Vec3Dot( expanded, xyz ) - expanded[3];
			assert( arrayIndex == (sideIndex >> 5) );
			assert( bitMask == (1u << (sideIndex & 31)) );
			if ( dist > 0.1f )
			{
				if ( !( pt->frontBits[arrayIndex] & bitMask ) )
				{
					pt->frontBits[arrayIndex] |= bitMask;
					pt->frontCount++;
				}
			}
			else if ( dist < -0.1f )
			{
				pt->backBits[arrayIndex] |= bitMask;
			}
		}
		bitMask <<= 1;
		if ( !bitMask )
		{
			bitMask = 1;
			arrayIndex++;
		}
	}
	return pointCount;
}

/*
==================
BrushToPoints

Intersects every triple of (expanded) brush planes and passes the points to the callback
==================
*/
static int BrushToPoints( bspbrush_t *brush, side_t *sides, unsigned int sideCount, float capsuleRadius, float capsuleOffsetZ, qboolean skipBevels, brushPointCallback_t callback )
{
	int			sideIndex[3];
	int			planeNums[3];
	vec4_t		planes[3];
	const float	*planeVecsArray[3];
	vec3_t		xyz;
	int			numHullPoints;
	assert( &mapplanes[0].normal[3] == &mapplanes[0].dist );
	assert( capsuleRadius >= 0.0f );
	assert( capsuleOffsetZ >= 0.0f );

	planeVecsArray[0] = planes[0];
	planeVecsArray[1] = planes[1];
	planeVecsArray[2] = planes[2];

	numHullPoints = 0;
	for ( sideIndex[0] = 0; sideIndex[0] < sideCount - 2; sideIndex[0]++ )
	{
		if ( skipBevels && sides[sideIndex[0]].bevel )
			continue;
		planeNums[0] = sides[sideIndex[0]].planenum;
		ExpandPlaneForCapsule( &mapplanes[planeNums[0]], capsuleRadius, capsuleOffsetZ, planes[0] );
		for ( sideIndex[1] = sideIndex[0] + 1; sideIndex[1] < sideCount - 1; sideIndex[1]++ )
		{
			if ( skipBevels && sides[sideIndex[1]].bevel )
				continue;
			planeNums[1] = sides[sideIndex[1]].planenum;
			if ( planeNums[1] == planeNums[0] )
				continue;
			ExpandPlaneForCapsule( &mapplanes[planeNums[1]], capsuleRadius, capsuleOffsetZ, planes[1] );
			for ( sideIndex[2] = sideIndex[1] + 1; sideIndex[2] < sideCount; sideIndex[2]++ )
			{
				if ( skipBevels && sides[sideIndex[2]].bevel )
					continue;
				planeNums[2] = sides[sideIndex[2]].planenum;
				if ( planeNums[2] == planeNums[1] || planeNums[2] == planeNums[0] )
					continue;
				ExpandPlaneForCapsule( &mapplanes[planeNums[2]], capsuleRadius, capsuleOffsetZ, planes[2] );
				if ( !IntersectPlanes( planeVecsArray, xyz ) )
					continue;
				SnapPointToIntersectingPlanes( planeVecsArray, xyz, 0.25f, 0.01f );
				numHullPoints = callback( brush, sides, sideCount, capsuleRadius, capsuleOffsetZ, planeNums, skipBevels, xyz, numHullPoints );
			}
		}
	}
	return numHullPoints;
}

/*
==================
PointInList
==================
*/
static qboolean PointInList( const vec3_t *points, int pointCount, const vec3_t xyz )
{
	int		i;

	for ( i = 0; i < pointCount; i++ )
	{
		if ( Vec3CompareCustomEpsilon( points[i], xyz, 0.1f ) )
			return qtrue;
	}
	return qfalse;
}

/*
==================
AddPlanePoint
==================
*/
static int AddPlanePoint( const vec3_t xyz, vec3_t *points, int pointCount, int maxPoints )
{
	int i;

	for ( i = 0; i < pointCount; ++i )
	{
		if ( Vec3CompareEpsilon( xyz, points[i] ) )
			return pointCount;
	}
	if ( pointCount == maxPoints )
		Error( "Winding point limit (%i) exceeded on brush face", maxPoints );
	Vec3Copy( xyz, points[pointCount] );
	return pointCount + 1;
}

/*
==================
GetPlanePoints
==================
*/
static int GetPlanePoints( int planenum, const SimplePlaneIntersection *points, int pointCount, vec3_t *planePoints, int maxPoints )
{
	int i;
	int planePointCount;

	planePointCount = 0;
	for ( i = 0; i < pointCount; ++i )
	{
		if ( planenum == points[i].planeIndex[0] || planenum == points[i].planeIndex[1] || planenum == points[i].planeIndex[2] )
			planePointCount = AddPlanePoint( points[i].xyz, planePoints, planePointCount, maxPoints );
	}
	return planePointCount;
}

/*
==================
GetProjectionAxes

The two axes of the plane's 2D projection (the major axis of the normal is dropped)
==================
*/
static void GetProjectionAxes( const vec3_t normal, int *i, int *j )
{
	int		axis;

	axis = 0;
	if ( fabs( normal[0] ) < fabs( normal[1] ) )
		axis = 1;
	if ( fabs( normal[axis] ) < fabs( normal[2] ) )
		axis = 2;

	*i = ~axis & 1;
	*j = ~axis & 2;
}

/*
==================
WindingFromBrushPoints
==================
*/
static winding_t *WindingFromBrushPoints( bspbrush_t *brush, int planenum, const SimplePlaneIntersection *points, int pointCount )
{
	vec3_t planePoints[64];
	int planePointCount;

	planePointCount = GetPlanePoints( planenum, points, pointCount, planePoints, ARRAY_COUNT( planePoints ) );
	if ( planePointCount < 3 )
		return NULL;
	return WindingFromPoints( mapplanes[planenum].normal, planePoints, planePointCount );
}

/*
==================
CreateBrushWindings

makes basewindigs for sides and mins / maxs for the brush
returns false if the brush doesn't enclose a valid volume
==================
*/
qboolean CreateBrushWindings( bspbrush_t *brush )
{
	unsigned int pointTotal;
	int		sideIndex;

	if ( !brush->sideCount )
		return qfalse;
	pointTotal = BrushToPoints( brush, brush->sides, brush->sideCount, 0, 0, qtrue, AddBrushPoint );
	if ( pointTotal < 4 )
		return qfalse;
	for ( sideIndex = 0; sideIndex < brush->sideCount; sideIndex++ )
	{
		assert( brush->sides[sideIndex].winding == NULL );
		if ( brush->sides[sideIndex].bevel )
			continue;
		brush->sides[sideIndex].winding = WindingFromBrushPoints( brush, brush->sides[sideIndex].planenum, brushPoints.brush, pointTotal );
		CheckWindingPlane( brush->sides[sideIndex].winding, mapplanes[brush->sides[sideIndex].planenum].normal, mapplanes[brush->sides[sideIndex].planenum].dist );
	}
	return BoundBrush( brush );
}

/*
==================
RemapAdjacencyWinding
==================
*/
void RemapAdjacencyWinding( bspbrush_t *brush, adjacencyWinding_t *w )
{
	int i, sideIndex;

	for ( i = 0; i < w->numsides; ++i )
	{
		for ( sideIndex = 0; sideIndex < brush->collisionSideCount; ++sideIndex )
		{
			if ( brush->collisionSides[sideIndex].planenum == w->sides[i] )
			{
				w->sides[i] = sideIndex;
				break;
			}
		}
		assert( sideIndex < brush->collisionSideCount );
	}
}

/*
==================
CreateBrushCollisionWindings
==================
*/
void CreateBrushCollisionWindings( bspbrush_t *brush )
{
	unsigned int pointTotal;
	int sideIndex;
	int planeNum;
	bool skipSide;

	pointTotal = BrushToPoints( brush, brush->collisionSides, brush->collisionSideCount, 0, 0, qfalse, AddBrushPoint );
	if ( pointTotal < 4 )
		return;
	for ( sideIndex = 0; sideIndex < brush->collisionSideCount; ++sideIndex )
	{
		assert( brush->collisionSides[sideIndex].adjacencyWinding == NULL );
		if ( !brush->collisionSides[sideIndex].winding )
			continue;
		skipSide = brush->collisionSides[sideIndex].contents == CONTENTS_SOLID && ( brush->collisionSides[sideIndex].surfaceFlags & SURF_NODRAW );
		if ( skipSide )
			continue;
		if ( !( brush->collisionSides[sideIndex].contents & MASK_ADJACENCY ) )
			continue;
		planeNum = brush->collisionSides[sideIndex].planenum;
		brush->collisionSides[sideIndex].adjacencyWinding = BuildBrushdAdjacencyWindingForSide( NULL, mapplanes[planeNum].normal, planeNum, brushPoints.brush, pointTotal, NULL, 0 );
		if ( brush->collisionSides[sideIndex].adjacencyWinding )
			RemapAdjacencyWinding( brush, brush->collisionSides[sideIndex].adjacencyWinding );
	}
}

/*
==================
WriteBspBrushMap
==================
*/
void WriteBspBrushMap (char *name, bspbrush_t *list)
{
	FILE	*outFile;
	unsigned int	i;
	int		brushCount;
	winding_t	*w;

	_printf ("writing %s\n", name);
	outFile = fopen (name, "wb");
	if (!outFile)
		Error ("Can't write %s\b", name);

	fprintf (outFile, "{\n\"classname\" \"worldspawn\"\n");

	for ( brushCount = 0; list ; list=list->next, brushCount++ )
	{
		fprintf (outFile, "{\n");
		for (i=0 ; i<(unsigned int)list->sideCount ; i++)
		{
			w = list->sides[i].winding;
			if ( !w )
				continue;

			fprintf (outFile,"( %.0f %.0f %.0f ) ", w->pts[0][0], w->pts[0][1], w->pts[0][2]);
			fprintf (outFile,"( %.0f %.0f %.0f ) ", w->pts[1][0], w->pts[1][1], w->pts[1][2]);
			fprintf (outFile,"( %.0f %.0f %.0f ) ", w->pts[2][0], w->pts[2][1], w->pts[2][2]);

			fprintf (outFile, "%s 0 0 0 1 1\n", Material_GetName( list->sides[i].shaderInfo ) );
		}
		fprintf (outFile, "}\n");
	}
	fprintf (outFile, "}\n");

	fclose (outFile);

}

/*
================
FilterBrushIntoTree_r
================
*/
static int FilterBrushIntoTree_r( bspbrush_t *b, node_t *node ) {
	bspbrush_t		*front, *back;
	int				c;
	float			brushVolume;
	float			nodeVolume;

	if ( !b ) {
		return 0;
	}

	// add it to the leaf list
	if ( node->planenum == PLANENUM_LEAF ) {
		b->next = node->brushlist;
		node->brushlist = b;

		// classify the leaf by the structural brush
		if ( !b->detail ) {
			if ( b->isOpaque ) {
				brushVolume = BoundsVolume( b->mins, b->maxs );
				nodeVolume = BoundsVolume( node->mins, node->maxs );
				if ( brushVolume >= I_fmin( 1.0f, (float)(nodeVolume * 0.125) ) ) {
					node->opaque = qtrue;
				}
			}
		}

		return 1;
	}

	// split it by the node plane
	SplitBrush ( b, node->planenum, &front, &back );
	FreeBrush( b );

	c = 0;
	c += FilterBrushIntoTree_r( front, node->children[0] );
	c += FilterBrushIntoTree_r( back, node->children[1] );

	return c;
}

//============================================================

/*
==================
FilterDetailBrushesIntoTree
==================
*/
void FilterDetailBrushesIntoTree( entity_t *e, tree_t *tree ) {
	bspbrush_t			*b, *newb;
	int					c_unique, c_clusters;

	qprintf( "----- FilterDetailBrushesIntoTree -----\n");

	c_unique = 0;
	c_clusters = 0;
	for ( b = e->brushes ; b ; b = b->next ) {
		if ( !b->detail ) {
			continue;
		}
		c_unique++;
		newb = CopyBrush( b );
		c_clusters += FilterBrushIntoTree_r( newb, tree->headnode );

	}

	qprintf( "%5i detail brushes\n", c_unique );
	qprintf( "%5i cluster references\n", c_clusters );
}

/*
================
FilterStructuralBrushesIntoTree
================
*/
void FilterStructuralBrushesIntoTree( entity_t *e, tree_t *tree ) {
	bspbrush_t			*b, *newb;
	int					c_unique, c_clusters;

	qprintf( "----- FilterStructuralBrushesIntoTree -----\n");

	c_unique = 0;
	c_clusters = 0;
	for ( b = e->brushes ; b ; b = b->next ) {
		if ( b->detail ) {
			continue;
		}
		c_unique++;
		newb = CopyBrush( b );
		c_clusters += FilterBrushIntoTree_r( newb, tree->headnode );

	}

	qprintf( "%5i structural brushes\n", c_unique );
	qprintf( "%5i cluster references\n", c_clusters );
}

//=====================================================================================

/*
================
AllocTree
================
*/
tree_t *AllocTree (void)
{
	tree_t	*tree;

	tree = (tree_t *)malloc(sizeof(*tree));
	memset (tree, 0, sizeof(*tree));
	ClearBounds (tree->mins, tree->maxs);

	return tree;
}

/*
================
AllocNode
================
*/
node_t *AllocNode (void)
{
	node_t	*node;

	node = (node_t *)malloc(sizeof(*node));
	memset (node, 0, sizeof(*node));

	return node;
}

/*
=====================
WindingIsTiny
=====================
*/
qboolean WindingIsTiny (winding_t *w)
{
	/*
	if (WindingArea (w) < 1)
		return qtrue;
	return qfalse;
*/
	int		i, prevIndex;
	int		edges;

	edges = 0;
	for (prevIndex=w->ptCount-1, i=0 ; i<w->ptCount ; prevIndex=i, i++)
	{
		if (Vec3DistanceSq( w->pts[prevIndex], w->pts[i] ) > EDGE_LENGTH * EDGE_LENGTH)
		{
			if (++edges == 3)
				return qfalse;
		}
	}
	return qtrue;
}

/*
================
RemoveTinyBrushSides
================
*/
static bool RemoveTinyBrushSides( bspbrush_t *brush )
{
	int sideIndex;
	int tinySideCount;
	int sideCount;
	winding_t *w;
	bool valid;

	tinySideCount = 0;
	sideCount = 0;
	for ( sideIndex = 0; sideIndex < brush->sideCount; ++sideIndex )
	{
		w = brush->sides[sideIndex].winding;
		if ( !w || WindingIsTiny( w ) )
		{
			++tinySideCount;
			if ( !brush->sides[sideIndex].bevel )
			{
				if ( w )
					FreeWinding( w );
				continue;
			}
		}
		brush->sides[sideCount] = brush->sides[sideIndex];
		++sideCount;
	}
	valid = brush->sideCount - tinySideCount >= 4;
	brush->sideCount = sideCount;
	return valid;
}

/*
================
ClipBrush
================
*/
bspbrush_t *ClipBrush( bspbrush_t *brush, int planenum )
{
	bspbrush_t *newbrush;
	int iter;

	newbrush = AllocBrush( brush->sideCount + 1 );
	memcpy( newbrush, brush, offsetof( bspbrush_t, sides ) + sizeof( side_t ) * brush->sideCount );
	for ( iter = 0; iter < brush->sideCount; ++iter )
		newbrush->sides[iter].winding = NULL;
	newbrush->sideCount = brush->sideCount + 1;
	newbrush->sides[brush->sideCount].planenum = planenum ^ 1;
	if ( !CreateBrushWindings( newbrush ) || !RemoveTinyBrushSides( newbrush ) )
	{
		FreeBrush( newbrush );
		return NULL;
	}
	return newbrush;
}

/*
================
SplitBrush
================
*/
void SplitBrush( bspbrush_t *brush, int planenum, bspbrush_t **front, bspbrush_t **back )
{
	int i, k;
	winding_t *w;
	plane_t *plane;
	float d, d_front, d_back;

	*front = *back = NULL;
	plane = &mapplanes[planenum];
	d_front = d_back = 0;
	for ( i = 0; i < brush->sideCount; ++i )
	{
		w = brush->sides[i].winding;
		if ( !w )
			continue;
		for ( k = 0; k < w->ptCount; ++k )
		{
			d = Vec3Dot( w->pts[k], plane->normal ) - plane->dist;
			if ( d > d_front )
				d_front = d;
			if ( d < d_back )
				d_back = d;
		}
	}
	if ( d_front < 0.1f )
	{
		*back = CopyBrush( brush );
		return;
	}
	if ( d_back > -0.1f )
	{
		*front = CopyBrush( brush );
		return;
	}
	*front = ClipBrush( brush, planenum );
	*back = ClipBrush( brush, planenum ^ 1 );
}

/*
==================
BrushOnPlaneSide
==================
*/
int BrushOnPlaneSide( bspbrush_t *brush, const vec3_t normal, float dist, float epsilon )
{
	int			i, idx;
	winding_t	*w;
	float		d;
	qboolean	anyFront, anyBack;
	qboolean	onPlane;

	anyFront = qfalse;
	anyBack = qfalse;
	for ( i = 0; i < brush->sideCount; i++ )
	{
		w = brush->sides[i].winding;
		if ( !w )
			continue;
		assert( w->ptCount );

		onPlane = qtrue;
		for ( idx = 0; idx < w->ptCount; idx++ )
		{
			d = Vec3Dot( w->pts[idx], normal ) - dist;
			if ( d > epsilon )
			{
				if ( anyBack )
					return SIDE_CROSS;
				anyFront = qtrue;
				onPlane = qfalse;
			}
			else if ( d < -epsilon )
			{
				if ( anyFront )
					return SIDE_CROSS;
				anyBack = qtrue;
				onPlane = qfalse;
			}
		}
		if ( onPlane )
			return SIDE_ON;
	}

	assertWithInt( anyFront || anyBack, brush->sideCount );
	return anyFront ? SIDE_FRONT : SIDE_BACK;
}

/*
==================
BrushContainsPoints
==================
*/
static qboolean BrushContainsPoints( bspbrush_t *brush, float capsuleRadius, float capsuleOffsetZ, const vec3_t *points, unsigned int pointCount )
{
	int		sideNum;
	int		pointIndex;
	vec4_t	pl;
	plane_t	*brushPlane;
	float	dist;

	for ( sideNum = 0; sideNum < brush->sideCount; sideNum++ )
	{
		if ( brush->sides[sideNum].bevel )
			continue;
		brushPlane = &mapplanes[brush->sides[sideNum].planenum];
		ExpandPlaneForCapsule( brushPlane, capsuleRadius, capsuleOffsetZ, pl );
		for ( pointIndex = 0; pointIndex < pointCount; pointIndex++ )
		{
			dist = Vec3Dot( points[pointIndex], pl ) - pl[3];
			if ( dist > 0.1f )
				return qfalse;
		}
	}
	return qtrue;
}

/*
==================
BrushContainsPoint
==================
*/
qboolean BrushContainsPoint( bspbrush_t *brush, const vec3_t point )
{
	int sideIndex;
	plane_t *plane;
	float dist;

	for ( sideIndex = 0; sideIndex < brush->sideCount; ++sideIndex )
	{
		if ( brush->sides[sideIndex].bevel )
			continue;
		plane = &mapplanes[brush->sides[sideIndex].planenum];
		dist = Vec3Dot( point, plane->normal ) - plane->dist;
		if ( dist > 0.1f )
			return qfalse;
	}
	return qtrue;
}

/*
==================
NeighborsContainSidePoints
==================
*/
static qboolean NeighborsContainSidePoints( int sideIndex, int pointCount, float capsuleRadius, float capsuleOffsetZ, bspbrush_t **neighbors, int neighborCount )
{
	vec3_t			newBrushPts[MAX_BRUSH_POINTS];
	int				newBrushPtCount;
	int				arrayIndex;
	unsigned int	bitMask;
	int				pointIndex;
	int				neighborIndex;

	newBrushPtCount = 0;
	arrayIndex = sideIndex >> 5;
	bitMask = 1 << ( sideIndex & 31 );
	for ( pointIndex = 0; pointIndex < pointCount; pointIndex++ )
	{
		if ( brushPoints.capsule[pointIndex].backBits[arrayIndex] & bitMask )
			continue;
		if ( brushPoints.capsule[pointIndex].frontCount > 1 )
			continue;
		if ( brushPoints.capsule[pointIndex].frontCount && !( brushPoints.capsule[pointIndex].frontBits[arrayIndex] & bitMask ) )
			continue;
		assert( newBrushPtCount < ARRAY_COUNT( newBrushPts ) );
		Vec3Copy( brushPoints.capsule[pointIndex].xyz, newBrushPts[newBrushPtCount] );
		newBrushPtCount++;
	}

	for ( neighborIndex = 0; neighborIndex < neighborCount; neighborIndex++ )
	{
		if ( BrushContainsPoints( neighbors[neighborIndex], capsuleRadius, capsuleOffsetZ, newBrushPts, newBrushPtCount ) )
			return qtrue;
	}
	return qfalse;
}

/*
==================
CountPointsCulled
==================
*/
static void CountPointsCulled( int *soloPointsCulled, int *totalPointsCulled, int sideCount, int pointCount )
{
	int				pointIndex;
	int				sideIndex;
	capsulePoint_t	*point;

	memset( soloPointsCulled, 0, sideCount * sizeof( int ) );
	memset( totalPointsCulled, 0, sideCount * sizeof( int ) );
	for ( pointIndex = 0; pointIndex < pointCount; pointIndex++ )
	{
		point = &brushPoints.capsule[pointIndex];
		if ( !point->frontCount )
			continue;
		for ( sideIndex = 0; sideIndex < sideCount; sideIndex++ )
		{
			if ( point->frontBits[sideIndex >> 5] & ( 1 << ( sideIndex & 31 ) ) )
			{
				totalPointsCulled[sideIndex]++;
				if ( point->frontCount == 1 )
				{
					soloPointsCulled[sideIndex]++;
					break;
				}
			}
		}
	}
}

/*
==================
CullSidePoints
==================
*/
static void CullSidePoints( int *soloPointsCulled, int *totalPointsCulled, int culledSideIndex, int sideCount, int pointCount )
{
	int				pointIndex;
	int				sideIndex;
	int				arrayIndex;
	unsigned int	bitMask;
	capsulePoint_t	*pt;

	arrayIndex = culledSideIndex >> 5;
	bitMask = 1 << ( culledSideIndex & 31 );
	for ( pointIndex = 0; pointIndex < pointCount; pointIndex++ )
	{
		pt = &brushPoints.capsule[pointIndex];
		if ( !pt->frontCount )
			continue;
		if ( pt->frontBits[arrayIndex] & bitMask )
		{
			pt->frontBits[arrayIndex] &= ~bitMask;
			pt->frontCount--;
			totalPointsCulled[culledSideIndex]--;
			if ( !pt->frontCount )
			{
				soloPointsCulled[culledSideIndex]--;
			}
			else if ( pt->frontCount == 1 )
			{
				for ( sideIndex = 0; sideIndex < sideCount; sideIndex++ )
				{
					if ( pt->frontBits[sideIndex >> 5] & ( 1 << ( sideIndex & 31 ) ) )
					{
						soloPointsCulled[sideIndex]++;
						break;
					}
				}
			}
		}
	}
	sanityCheck( soloPointsCulled[culledSideIndex] == 0 );
	sanityCheck( totalPointsCulled[culledSideIndex] == 0 );
}

/*
==================
NextSideToCull
==================
*/
static int NextSideToCull( unsigned int sideCount, const int *soloPointsCulled, int startSideIndex )
{
	int		sideIndex;

	for ( sideIndex = startSideIndex + 1; sideIndex < sideCount; sideIndex++ )
	{
		assert( soloPointsCulled[sideIndex] >= 0 );
		if ( soloPointsCulled[sideIndex] > 0 )
			return sideIndex;
	}
	return sideCount;
}

/*
==================
RemoveRedundantSidesForCapsule
==================
*/
static int RemoveRedundantSidesForCapsule( bspbrush_t *brush, bspbrush_t **neighbors, int neighborCount, float capsuleRadius, float capsuleOffsetZ, unsigned char pass, unsigned char *sideRedundantCount )
{
	unsigned int	ptCount;
	int		totalPointsCulled[MAX_COLLISION_SIDES];
	int		soloPointsCulled[MAX_COLLISION_SIDES];
	int		sideIndex;
	int		redundantCount;

	ptCount = BrushToPoints( brush, brush->collisionSides, brush->collisionSideCount, capsuleRadius, capsuleOffsetZ, qfalse, AddCapsulePoint );
	assertWithInt( ptCount >= 4, ptCount );

	CountPointsCulled( soloPointsCulled, totalPointsCulled, brush->collisionSideCount, ptCount );
	redundantCount = 0;
	sideIndex = FIRST_NON_BBOX_SIDE - 1;
	for ( ;; )
	{
		sideIndex = NextSideToCull( brush->collisionSideCount, soloPointsCulled, sideIndex );
		if ( sideIndex == brush->collisionSideCount )
			break;
		if ( sideRedundantCount[sideIndex] != pass )
			continue;
		if ( !NeighborsContainSidePoints( sideIndex, ptCount, capsuleRadius, capsuleOffsetZ, neighbors, neighborCount ) )
			continue;
		redundantCount++;
		sideRedundantCount[sideIndex]++;
		CullSidePoints( soloPointsCulled, totalPointsCulled, sideIndex, brush->collisionSideCount, ptCount );
		sideIndex = FIRST_NON_BBOX_SIDE - 1;
	}
	return redundantCount;
}

/*
==================
RemoveRedundantCollisionSides
==================
*/
static void RemoveRedundantCollisionSides( bspbrush_t *brush, bspbrush_t **neighbors, int neighborCount )
{
	struct
	{
		float	radius;
		float	offsetZ;
	} capsules[2];
	unsigned char	redundantTotal[MAX_COLLISION_SIDES];
	unsigned char	methodCount;
	unsigned char	method;
	int				redundantCount;
	unsigned char	pass;
	unsigned int	sideIndex;
	unsigned int	usedSideIndex;

	capsules[0].radius = 0.0f;
	capsules[0].offsetZ = 0.0f;
	capsules[1].radius = 15.0f;
	capsules[1].offsetZ = 20.0f;
	methodCount = ARRAY_COUNT( capsules );
	memset( redundantTotal, 0, brush->collisionSideCount );

	redundantCount = 0;
	pass = 0;
	for ( method = 0; method < methodCount; method++ )
	{
		if ( !( brushMethod & ( 1 << method ) ) )
			continue;
		redundantCount = RemoveRedundantSidesForCapsule( brush, neighbors, neighborCount, capsules[method].radius, capsules[method].offsetZ, pass, redundantTotal );
		if ( !redundantCount )
			return;
		pass++;
	}

	if ( brush->collisionSides == brush->sides )
	{
		assertMsg( brush->collisionSideCount == brush->sideCount, "%i, %i", brush->collisionSideCount, brush->sideCount );
		brush->collisionSides = (side_t *)malloc( brush->collisionSideCount * sizeof( side_t ) );
		memcpy( brush->collisionSides, brush->sides, brush->collisionSideCount * sizeof( side_t ) );
	}

	usedSideIndex = FIRST_NON_BBOX_SIDE;
	for ( sideIndex = FIRST_NON_BBOX_SIDE; sideIndex < brush->collisionSideCount; sideIndex++ )
	{
		if ( redundantTotal[sideIndex] == pass )
			continue;
		if ( usedSideIndex != sideIndex )
		{
			sanityCheck( brush->collisionSides != brush->sides );
			sanityCheck( usedSideIndex < sideIndex );
			brush->collisionSides[usedSideIndex] = brush->collisionSides[sideIndex];
		}
		usedSideIndex++;
	}
	sanityCheck( usedSideIndex == brush->collisionSideCount - redundantCount );
	brush->collisionSideCount -= redundantCount;
	c_brushSidesRemoved += redundantCount;
}

/*
==================
AddBevelSide
==================
*/
static void AddBevelSide( bspbrush_t *brush, bspbrush_t *neighbor, int sideIndex )
{
	int			planenum;
	MaterialRaw	*shaderInfo;
	MaterialRaw	*lightmapData;
	plane_t		*plane;
	qboolean	addBevel;
	int			k, vertNum;
	winding_t	*polygon;
	float		d;
	unsigned int	matches;
	side_t		*outSides;

	if ( brush->collisionSideCount == MAX_COLLISION_SIDES )
		return;

	planenum = neighbor->collisionSides[sideIndex].planenum;
	shaderInfo = neighbor->collisionSides[sideIndex].shaderInfo;
	lightmapData = neighbor->collisionSides[sideIndex].lightmapInfo;
	plane = &mapplanes[planenum];
	addBevel = qfalse;
	for ( k = 0; k < brush->collisionSideCount; k++ )
	{
		if ( ( brush->collisionSides[k].planenum ^ planenum ) <= 1 )
			return;
		polygon = brush->collisionSides[k].winding;
		if ( !polygon )
			continue;
		matches = 0;
		for ( vertNum = 0; vertNum < polygon->ptCount; vertNum++ )
		{
			d = Vec3Dot( polygon->pts[vertNum], plane->normal ) - plane->dist;
			if ( d > 0.1f )
				return;
			if ( d > -0.1f )
				matches++;
		}
		if ( matches >= 2 )
		{
			if ( matches == polygon->ptCount )
				return;
			addBevel = qtrue;
		}
	}

	if ( !addBevel )
		return;

	outSides = (side_t *)malloc( ( brush->collisionSideCount + 1 ) * sizeof( side_t ) );
	memcpy( outSides, brush->collisionSides, brush->collisionSideCount * sizeof( side_t ) );
	if ( brush->collisionSides != brush->sides )
		free( brush->collisionSides );
	brush->collisionSides = outSides;
	memset( &brush->collisionSides[brush->collisionSideCount], 0, sizeof( side_t ) );
	brush->collisionSides[brush->collisionSideCount].planenum = planenum;
	brush->collisionSides[brush->collisionSideCount].shaderInfo = shaderInfo;
	brush->collisionSides[brush->collisionSideCount].lightmapInfo = lightmapData;
	brush->collisionSides[brush->collisionSideCount].bevel = qtrue;
	brush->collisionSideCount++;
}

/*
==================
AddBrushPairBevels
==================
*/
static void AddBrushPairBevels( bspbrush_t **brushes )
{
	int		sideIndex;

	for ( int i = 0; i <= 1; i++ )
	{
		for ( sideIndex = FIRST_NON_BBOX_SIDE; sideIndex < brushes[i]->collisionSideCount; sideIndex++ )
			AddBevelSide( brushes[1 - i], brushes[i], sideIndex );
	}
}

/*
==================
BrushBoundsTouch
==================
*/
static qboolean BrushBoundsTouch( bspbrush_t *b1, bspbrush_t *b2, float epsilon )
{
	int		i;

	for ( i = 0; i < 3; i++ )
	{
		if ( b1->mins[i] > b2->maxs[i] + epsilon )
			return qfalse;
		if ( b2->mins[i] > b1->maxs[i] + epsilon )
			return qfalse;
	}
	return qtrue;
}

/*
==================
GetBrushNeighbors
==================
*/
static int GetBrushNeighbors( bspbrush_t *refBrush, bspbrush_t *ebrushes, bspbrush_t **neighbors, int neighborLimit )
{
	int			neighborCount;
	bspbrush_t	*b;

	assert( refBrush );
	assert( ebrushes );
	assert( neighbors );
	assert( neighborLimit > 0 );

	neighborCount = 0;

	for ( b = ebrushes; b; b = b->next )
	{
		if ( b->contents != refBrush->contents )
			continue;
		if ( !BrushBoundsTouch( refBrush, b, -0.1f ) )
			continue;
		if ( b == refBrush )
			continue;

		assert( neighborCount < neighborLimit );
		neighbors[neighborCount++] = b;
		if ( neighborCount == neighborLimit )
			return neighborCount;
	}
	return neighborCount;
}

/*
==================
AddBrushNeighborBevels
==================
*/
void AddBrushNeighborBevels( bspbrush_t *brushList )
{
	double		start, end;
	bspbrush_t	*brushes[2];
	bspbrush_t	*neighbors[256];
	int			neighborCount;
	int brushTotal;
	int idx;

	start = I_FloatTime();
	if ( !entity_num )
		_printf( "Adding brush neighbor bevels...\n" );
	brushTotal = 0;
	for ( brushes[1] = brushList; brushes[1]; brushes[1] = brushes[1]->next )
	{
		brushTotal++;
		brushes[1]->collisionSideCount = brushes[1]->sideCount;
		brushes[1]->collisionSides = brushes[1]->sides;
		if ( brushes[1]->noBspOutput )
			continue;
		for ( brushes[0] = brushList; brushes[0] != brushes[1]; brushes[0] = brushes[0]->next )
		{
			assert( brushes[0] );

			if ( brushes[0]->noBspOutput )
				continue;
			if ( !BrushBoundsTouch( brushes[0], brushes[1], -0.1f ) )
				continue;

			AddBrushPairBevels( brushes );
		}
	}

	if ( !entity_num )
		_printf( "Removing redundant brush collision planes...\n" );

	idx = 0;
	for ( brushes[0] = brushList; brushes[0]; brushes[0] = brushes[0]->next )
	{
		assert( brushes[0]->collisionSideCount >= FIRST_NON_BBOX_SIDE );
		idx++;
		if ( brushes[0]->noBspOutput )
			continue;
		if ( brushes[0]->collisionSideCount == FIRST_NON_BBOX_SIDE )
			continue;

		neighborCount = GetBrushNeighbors( brushes[0], brushList, neighbors, ARRAY_COUNT( neighbors ) );
		if ( !neighborCount )
			continue;

		RemoveRedundantCollisionSides( brushes[0], neighbors, neighborCount );
		assert( brushes[0]->collisionSideCount >= FIRST_NON_BBOX_SIDE );
	}

	end = I_FloatTime();
	if ( !entity_num )
	{
		_printf( "removed %i brush sides\n", c_brushSidesRemoved );
		_printf( "elapsed time %.0f seconds\n", end - start );
	}
	for ( brushes[0] = brushList; brushes[0]; brushes[0] = brushes[0]->next )
		CreateBrushCollisionWindings( brushes[0] );

}
