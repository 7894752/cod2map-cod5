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

#include <limits.h>
#include <float.h>
#include "../src/universal/com_math.h"
#include "qbsp.h"
#include "../src/universal/assertive.h"

int			c_faceLeafs;
extern float	blockSize;
extern int		sweepSplit;

#define	SIDE_INVALID	0x80000000

typedef struct {
	int		planenum;
	int		value;
	int		splits;
} splitChoice_t;

static const float	splitNormalEpsilon[3] = { 0.96592581f, 0.99144489f, 1.0f };
static const float	splitSideEpsilon[3] = { 0.01f, 0.02f, 0.1f };
static const float	splitDistSqEpsilon[3] = { 0.2f * 0.2f, 0.05f * 0.05f, 0.0f };
static const float	splitPlaneEpsilon[3] = { 1.0f, 0.2f, 0.0f };

static float	*axialMins = NULL;
static float	*axialMaxs = NULL;
static float	*axialCoplanar = NULL;

/*
================
AllocBspFace
================
*/
bspface_t	*AllocBspFace( void ) {
	bspface_t	*f;

	f = (bspface_t *)malloc(sizeof(*f));
	memset( f, 0, sizeof(*f) );

	return f;
}

/*
================
FreeBspFace
================
*/
void	FreeBspFace( bspface_t *f ) {
	if ( f->w ) {
		FreeWinding( f->w );
	}
	free( f );
}

/*
================
SplitValue
================
*/
static int SplitValue( int facing, int front, int back, int splits ) {
	if ( !front || !back ) {
		return INT_MIN;
	}
	return 128 * facing - 256 * splits - abs( front - back );
}

static int CompareFloats( const void *a, const void *b );
/*
================
FaceSide
================
*/
static int FaceSide( bspface_t *face, const vec3_t normal, float dist, int pass ) {
	float	dot;
	float	minDist, maxDist;

	WindingDistanceBounds( face->w, normal, dist, &minDist, &maxDist );
	if ( minDist > -splitPlaneEpsilon[pass] && maxDist < splitPlaneEpsilon[pass] ) {
		return SIDE_INVALID;
	}
	if ( minDist * minDist < splitDistSqEpsilon[pass] || maxDist * maxDist < splitDistSqEpsilon[pass] ) {
		dot = Vec3Dot( normal, mapplanes[face->planenum].normal );
		if ( dot > splitNormalEpsilon[pass] ) {
			return SIDE_INVALID;
		}
	}
	if ( minDist > -splitSideEpsilon[pass] ) {
		return SIDE_FRONT;
	}
	if ( maxDist < splitSideEpsilon[pass] ) {
		return SIDE_BACK;
	}
	if ( minDist > -splitPlaneEpsilon[pass] || maxDist < splitPlaneEpsilon[pass] ) {
		return SIDE_INVALID;
	}
	return SIDE_CROSS;
}

/*
================
IsValidSplitPlane
================
*/
static qboolean IsValidSplitPlane( const vec4_t plane, bspface_t *list, int pass ) {
	bspface_t	*face;

	for ( face = list ; face ; face = face->next ) {
		if ( FaceSide( face, plane, plane[3], pass ) == SIDE_INVALID ) {
			return qfalse;
		}
	}
	return qtrue;
}

/*
================
SelectFaceSplit
================
*/
static void SelectFaceSplit( splitChoice_t *best, bspface_t *list, int pass ) {
	bspface_t	*split;
	bspface_t	*face;
	plane_t		*plane;
	int			splitCount, facingCount;
	int			frontCount, backCount;
	int			value;

	for ( split = list ; split ; split = split->next ) {
		plane = &mapplanes[ split->planenum ];
		facingCount = 0;
		frontCount = 0;
		backCount = 0;
		splitCount = 0;
		for ( face = list ; face ; face = face->next ) {
			if ( split->planenum == face->planenum ) {
				facingCount++;
				continue;
			}
			int side = FaceSide( face, plane->normal, plane->dist, pass );
			switch ( side ) {
			case SIDE_INVALID:
				goto nextSplit;
			case SIDE_FRONT:
				frontCount++;
				break;
			case SIDE_BACK:
				backCount++;
				break;
			case SIDE_CROSS:
				splitCount++;
				break;
			default:
				sanityCheckFail( "unhandled side" );
				break;
			}
		}
		value = SplitValue( facingCount, frontCount, backCount, splitCount );
		if ( value > best->value || ( value == best->value && splitCount < best->splits ) ) {
			best->planenum = split->planenum;
			best->value = value;
			best->splits = splitCount;
		}
nextSplit:
		;
	}
}

/*
================
CompareFloats
================
*/
static int CompareFloats( const void *a, const void *b ) {
	float	delta;

	delta = *(const float *)a - *(const float *)b;
	if ( delta < 0 ) {
		return -1;
	} else if ( delta > 0 ) {
		return 1;
	}
	return 0;
}

/*
================
SelectAxialSplit
================
*/
static void SelectAxialSplit( splitChoice_t *best, bspface_t *list, int faceCount, int pass ) {
	int			axis;
	int			axialMinMaxCount, axialCoplanarCount;
	int			i;
	bspface_t	*face;
	float		minCoord, maxCoord;
	int			minIndex, maxIndex, coplanarIndex;
	int			coplanarCount, frontCount, backCount, splitCount;
	int			starting, coplanarStarting;
	float		dist, nextCoord;
	int			value;
	vec4_t		plane;
	vec4_t		bestPlane;
	qboolean	ok;

	ok = qfalse;
	for ( axis = 0 ; axis < 3 ; axis++ ) {
		axialCoplanarCount = 0;
		axialMinMaxCount = 0;
		for ( face = list ; face ; face = face->next ) {
			minCoord = face->w->pts[0][axis];
			maxCoord = face->w->pts[0][axis];
			for ( i = 0 ; i < face->w->ptCount ; i++ ) {
				if ( minCoord > face->w->pts[i][axis] ) {
					minCoord = face->w->pts[i][axis];
				} else if ( maxCoord < face->w->pts[i][axis] ) {
					maxCoord = face->w->pts[i][axis];
				}
			}
			if ( maxCoord - minCoord < 0.001f ) {
				axialCoplanar[axialCoplanarCount] = ( minCoord + maxCoord ) * 0.5;
				axialCoplanarCount++;
			} else {
				axialMins[axialMinMaxCount] = minCoord;
				axialMaxs[axialMinMaxCount] = maxCoord;
				axialMinMaxCount++;
			}
		}
		assert( axialMinMaxCount <= faceCount );
		assert( axialCoplanarCount <= faceCount );
		assert( axialMinMaxCount + axialCoplanarCount == faceCount );

		qsort( axialMins, axialMinMaxCount, sizeof( float ), CompareFloats );
		qsort( axialMaxs, axialMinMaxCount, sizeof( float ), CompareFloats );
		qsort( axialCoplanar, axialCoplanarCount, sizeof( float ), CompareFloats );

		coplanarCount = 0;
		frontCount = 0;
		backCount = faceCount;
		splitCount = 0;
		minIndex = 0;
		maxIndex = 0;
		coplanarIndex = 0;
		starting = 0;
		coplanarStarting = 0;
		nextCoord = I_fmin( axialMins[0], axialCoplanar[0] );
		while ( nextCoord < FLT_MAX ) {
			dist = nextCoord;
			nextCoord = FLT_MAX;

			splitCount += starting;
			backCount -= starting;
			starting = 0;
			while ( minIndex < axialMinMaxCount && axialMins[minIndex] == dist ) {
				starting++;
				minIndex++;
			}
			if ( minIndex < axialMinMaxCount && axialMins[minIndex] < nextCoord ) {
				nextCoord = axialMins[minIndex];
			}

			while ( maxIndex < axialMinMaxCount && axialMaxs[maxIndex] == dist ) {
				frontCount++;
				splitCount--;
				maxIndex++;
			}
			if ( maxIndex < axialMinMaxCount && axialMaxs[maxIndex] < nextCoord ) {
				nextCoord = axialMaxs[maxIndex];
			}

			frontCount += coplanarStarting;
			coplanarCount -= coplanarStarting;
			coplanarStarting = 0;
			while ( coplanarIndex < axialCoplanarCount && axialCoplanar[coplanarIndex] == dist ) {
				coplanarStarting++;
				coplanarIndex++;
			}
			coplanarCount += coplanarStarting;
			backCount -= coplanarStarting;
			if ( coplanarIndex < axialCoplanarCount && axialCoplanar[coplanarIndex] < nextCoord ) {
				nextCoord = axialCoplanar[coplanarIndex];
			}

			assert( coplanarCount + frontCount + backCount + splitCount == faceCount );
			assert( coplanarCount >= 0 );
			assert( frontCount >= 0 );
			assert( backCount >= 0 );
			assert( splitCount >= 0 );

			if ( !frontCount || !backCount || abs( frontCount - backCount ) < faceCount / 2 ) {
				continue;
			}
			value = SplitValue( coplanarCount, frontCount, backCount, splitCount );
			if ( !( value > best->value || ( value == best->value && splitCount < best->splits ) ) ) {
				continue;
			}
			Vec3Clear( plane );
			plane[axis] = 1.0f;
			plane[3] = dist;
			if ( !IsValidSplitPlane( plane, list, pass ) ) {
				continue;
			}
			best->value = value;
			best->splits = splitCount;
			Vec4Copy( plane, bestPlane );
			ok = qtrue;
		}
	}

	if ( ok ) {
		best->planenum = FindFloatPlane( bestPlane, bestPlane[3] );
	}
}

/*
================
SelectSplitPlaneNumSweep
================
*/
static int SelectSplitPlaneNumSweep( node_t *node, bspface_t *list, int faceCount ) {
	splitChoice_t	best;
	qboolean		testFaces;
	int				roundNum;

	if ( !faceCount ) {
		return -1;
	}
	if ( faceCount == 1 ) {
		return list->planenum;
	}

	best.planenum = -1;
	best.value = INT_MIN;
	best.splits = INT_MAX;
	testFaces = qfalse;
	if ( faceCount <= 64 || ( node->maxs[0] - node->mins[0] < blockSize && node->maxs[1] - node->mins[1] < blockSize ) ) {
		testFaces = qtrue;
	}
	for ( roundNum = 0 ; roundNum < 3 && best.planenum < 0 ; roundNum++ ) {
		if ( testFaces ) {
			SelectFaceSplit( &best, list, roundNum );
		}
		SelectAxialSplit( &best, list, faceCount, roundNum );
		if ( best.planenum < 0 && !testFaces ) {
			SelectFaceSplit( &best, list, roundNum );
		}
	}
	return best.planenum;
}

/*
================
SelectSplitPlaneNum
================
*/
int SelectSplitPlaneNum( node_t *node, bspface_t *list, int pass ) {
	bspface_t	*split;
	bspface_t	*check;
	bspface_t	*bestSplit;
	int			splits, facing;
	int			front, back;
	plane_t		*plane;
	int			value, bestValue;
	int			i;
	vec3_t		normal;
	float		dist;
	int			planenum;

	// if it is crossing a block boundary, force a split
	if ( blockSize ) {
		for ( i = 0 ; i < 2 ; i++ ) {
			dist = blockSize * ( (float)floor( node->mins[i] / blockSize ) + 1.0f );
			if ( node->maxs[i] > dist ) {
				Vec3Clear( normal );
				normal[i] = 1;
				dist = FastRound( ( node->mins[i] + node->maxs[i] ) * 0.5 / blockSize ) * blockSize;
				sanityCheck( dist > node->mins[i] );
				sanityCheck( dist < node->maxs[i] );
				planenum = FindFloatPlane( normal, dist );
				assert( (planenum & 1) == 0 );
				return planenum;
			}
		}
	}

	// pick one of the face planes
	bestValue = INT_MIN;
	bestSplit = list;

	for ( split = list ; split ; split = split->next ) {
		split->checked = qfalse;
	}

	for ( split = list ; split ; split = split->next ) {
		if ( split->checked ) {
			continue;
		}
		plane = &mapplanes[ split->planenum ];
		splits = 0;
		facing = 0;
		front = 0;
		back = 0;
		for ( check = list ; check ; check = check->next ) {
			if ( check->planenum == split->planenum ) {
				facing++;
				check->checked = qtrue;	// won't need to test this plane again
				continue;
			}
			int side = FaceSide( check, plane->normal, plane->dist, pass );
			if ( side == SIDE_INVALID )
				goto nextSplit;
			if ( side == SIDE_CROSS )
				splits++;
			else if ( side == SIDE_FRONT )
				front++;
			else if ( side == SIDE_BACK )
				back++;
		}
		value = SplitValue( facing, front, back, splits );
		if ( plane->type < 3 ) {
			value += 5 * 128;		// axial is better
		}

		if ( value > bestValue ) {
			bestValue = value;
			bestSplit = split;
		}
nextSplit:
		;
	}

	if ( !bestSplit ) {
		return -1;
	}

	return bestSplit->planenum;
}

/*
================
CountFaceList
================
*/
int	CountFaceList( bspface_t *list ) {
	int		c;
	c = 0;
	for ( ; list ; list = list->next ) {
		c++;
	}
	return c;
}

/*
================
BuildFaceTree_r
================
*/
void	BuildFaceTree_r( node_t *node, bspface_t *list, int faceCount ) {
	bspface_t	*split;
	bspface_t	*next;
	int			side;
	plane_t		*plane;
	bspface_t	*newFace;
	bspface_t	*childLists[2];
	int			childCount[2];
	winding_t	*frontWinding, *backWinding;
	int			i;
	int			pass;
	int			planenum;

	if ( sweepSplit ) {
		planenum = SelectSplitPlaneNumSweep( node, list, faceCount );
	} else {
		planenum = -1;
		for ( pass = 0 ; pass < 3 ; pass++ ) {
			planenum = SelectSplitPlaneNum( node, list, pass );
			if ( planenum >= 0 ) {
				break;
			}
		}
	}

	// if we don't have any more faces, this is a node
	if ( planenum == -1 ) {
		node->planenum = PLANENUM_LEAF;
		c_faceLeafs++;
		return;
	}

	// partition the list
	node->planenum = planenum;
	plane = &mapplanes[ planenum ];
	childLists[0] = NULL;
	childLists[1] = NULL;
	childCount[0] = 0;
	childCount[1] = 0;
	for ( split = list ; split ; split = next ) {
		next = split->next;

		if ( split->planenum == node->planenum ) {
			FreeBspFace( split );
			continue;
		}

		side = WindingOnPlaneSide( split->w, plane->normal, plane->dist );

		if ( side == SIDE_CROSS ) {
			ClipWindingEpsilon( split->w, plane->normal, plane->dist, CLIP_EPSILON * 2,
				&frontWinding, &backWinding , qfalse);
			if ( frontWinding ) {
				newFace = AllocBspFace();
				newFace->w = frontWinding;
				newFace->next = childLists[0];
				newFace->planenum = split->planenum;
				childLists[0] = newFace;
				childCount[0]++;
			}
			if ( backWinding ) {
				newFace = AllocBspFace();
				newFace->w = backWinding;
				newFace->next = childLists[1];
				newFace->planenum = split->planenum;
				childLists[1] = newFace;
				childCount[1]++;
			}
			FreeBspFace( split );
		} else if ( side == SIDE_FRONT ) {
			split->next = childLists[0];
			childLists[0] = split;
			childCount[0]++;
		} else if ( side == SIDE_BACK ) {
			split->next = childLists[1];
			childLists[1] = split;
			childCount[1]++;
		}
	}

	// recursively process children
	for ( i = 0 ; i < 2 ; i++ ) {
		node->children[i] = AllocNode();
		node->children[i]->parent = node;
		Vec3Copy( node->mins, node->children[i]->mins );
		Vec3Copy( node->maxs, node->children[i]->maxs );
	}

	for ( i = 0 ; i < 3 ; i++ ) {
		if ( plane->normal[i] == 1 ) {
			node->children[0]->mins[i] = plane->dist;
			node->children[1]->maxs[i] = plane->dist;
			break;
		}
	}

	for ( i = 0 ; i < 2 ; i++ ) {
		BuildFaceTree_r ( node->children[i], childLists[i], childCount[i] );
	}
}

/*
================
FaceBSP

List will be freed before returning
================
*/
tree_t *FaceBSP( bspface_t *list ) {
	tree_t		*tree;
	bspface_t	*face;
	int			i;
	int			count;

	qprintf( "--- FaceBSP---\n" );

	tree = AllocTree ();

	count = 0;
	for ( face = list ; face ; face = face->next ) {
		count++;
		for ( i = 0 ; i < face->w->ptCount ; i++ ) {
			AddPointToBounds( face->w->pts[i], tree->mins, tree->maxs);
		}
	}
	qprintf( "%5i faces\n", count );

	tree->headnode = AllocNode();
	Vec3Copy( tree->mins, tree->headnode->mins );
	Vec3Copy( tree->maxs, tree->headnode->maxs );
	c_faceLeafs = 0;

	if ( sweepSplit ) {
		axialCoplanar = (float *)malloc( count * sizeof( float ) );
		axialMins = (float *)malloc( count * sizeof( float ) );
		axialMaxs = (float *)malloc( count * sizeof( float ) );
		BuildFaceTree_r ( tree->headnode, list, count );
		free( axialMaxs );
		free( axialMins );
		free( axialCoplanar );
	} else {
		BuildFaceTree_r ( tree->headnode, list, count );
	}

	qprintf( "%5i leafs\n", c_faceLeafs );

	return tree;
}

/*
=================
MakeVisibleBspFaceList
=================
*/
bspface_t	*MakeVisibleBspFaceList( bspbrush_t *list ) {
	bspbrush_t	*b;
	int			i;
	side_t		*s;
	winding_t	*w;
	bspface_t	*f, *flist;

	flist = NULL;
	for ( b = list ; b ; b = b->next ) {
		if ( b->detail && !b->portal ) {
			continue;
		}
		for ( i = 0 ; i < b->sideCount ; i++ ) {
			s = &b->sides[i];
			w = s->visibleHull;
			if ( !w ) {
				continue;
			}
			if ( b->detail && !( s->shaderInfo->info.surfaceFlags & SURF_PORTAL ) ) {
				continue;
			}
			f = AllocBspFace();
			f->w = CopyWinding( w );
			f->planenum = s->planenum & ~1;
			f->next = flist;
			flist = f;
		}
	}

	return flist;
}

static bool WindingIsInsideSolid( node_t *node, winding_t *w );

/*
=================
FilterVisibleBrushSides
=================
*/
void FilterVisibleBrushSides( bspbrush_t *list, tree_t *tree ) {
	bspbrush_t *b;
	int i;

	for ( b = list; b; b = b->next ) {
		for ( i = 0; i < b->sideCount; i++ ) {
			side_t *s = &b->sides[i];
			if ( s->visibleHull && WindingIsInsideSolid( tree->headnode, s->visibleHull ) ) {
				FreeWinding( s->visibleHull );
				s->visibleHull = NULL;
			}
		}
	}
}

/*
=================
WindingIsInsideSolid
=================
*/
static bool WindingIsInsideSolid( node_t *node, winding_t *w ) {
	bool inside;
	plane_t *plane;
	int side;
	winding_t *front, *back;

	for ( ;; ) {
		if ( node->opaque != 2 ) {
			return node->opaque == 1;
		}
		plane = &mapplanes[node->planenum];
		side = ClipWindingEpsilonInPlace( w, plane->normal, plane->dist, ON_EPSILON, &front, &back );
		if ( side == SIDE_ON ) {
			inside = WindingIsInsideSolid( node->children[0], w ) && WindingIsInsideSolid( node->children[1], w );
			return inside;
		}
		if ( side == SIDE_CROSS ) {
			inside = WindingIsInsideSolid( node->children[0], front ) && WindingIsInsideSolid( node->children[1], back );
			FreeWinding( front );
			FreeWinding( back );
			return inside;
		}
		node = node->children[side];
	}
}
