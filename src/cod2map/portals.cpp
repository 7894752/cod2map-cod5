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
#include "../src/universal/com_math.h"
#include "../src/universal/assertive.h"
#include "../common/q_shared.h"

int		c_active_portals;
int		c_peak_portals;
int		c_boundary;		// portal boundary counters (not used any more)
int		c_boundary_sides;

/*
===========
AllocPortal
===========
*/
portal_t *AllocPortal (void)
{
	portal_t	*p;

	if (numthreads == 1)
		c_active_portals++;
	if (c_active_portals > c_peak_portals)
		c_peak_portals = c_active_portals;

	p = (portal_t *)malloc (sizeof(portal_t));
	memset (p, 0, sizeof(portal_t));

	return p;
}

/*
=============
FreePortal
=============
*/
void FreePortal (portal_t *p)
{
	if (p->winding)
		FreeWinding (p->winding);
	if (numthreads == 1)
		c_active_portals--;
	free (p);
}

//==============================================================

/*
=============
Portal_Passable

Returns true if the portal has non-opaque leafs on both sides
=============
*/
qboolean Portal_Passable(portal_t *p) {
	if (!p->onnode) {
		return qfalse;	// to global outsideleaf
	}

	assert(p->nodes[0]->planenum == PLANENUM_LEAF && p->nodes[1]->planenum == PLANENUM_LEAF);

	if ( p->nodes[0]->opaque != 1 && p->nodes[1]->opaque != 1 ) {
		return qtrue;
	}

	return qfalse;
}

//=============================================================================

int		c_tinyportals;

/*
=============
AddPortalToNodes
=============
*/
void AddPortalToNodes (portal_t *p, node_t *front, node_t *back)
{
	if (p->nodes[0] || p->nodes[1])
		Error ("AddPortalToNode: already included");

	p->nodes[0] = front;
	p->next[0] = front->portals;
	front->portals = p;

	p->nodes[1] = back;
	p->next[1] = back->portals;
	back->portals = p;
}

/*
=============
RemovePortalFromNode
=============
*/
void RemovePortalFromNode (portal_t *portal, node_t *l)
{
	portal_t	**pp, *t;

	// remove reference to the current portal
	pp = &l->portals;
	for (;;)
	{
		t = *pp;
		if (!t)
			Error ("RemovePortalFromNode: portal not in leaf");

		if ( t == portal )
			break;

		if (t->nodes[0] == l)
			pp = &t->next[0];
		else if (t->nodes[1] == l)
			pp = &t->next[1];
		else
			Error ("RemovePortalFromNode: portal not bounding leaf");
	}

	if (portal->nodes[0] == l)
	{
		*pp = portal->next[0];
		portal->nodes[0] = NULL;
	}
	else if (portal->nodes[1] == l)
	{
		*pp = portal->next[1];
		portal->nodes[1] = NULL;
	}
}

//============================================================================

#define	SIDESPACE	8
/*
================
MakeHeadnodePortals

The created portals will face the global outside_node
================
*/
void MakeHeadnodePortals (tree_t *tree)
{
	vec3_t		bounds[2];
	int			i, j, n;
	portal_t	*p, *portals[6];
	plane_t		bplanes[6], *pl;
	node_t *node;

	node = tree->headnode;

	// pad with some space so there will never be null volume leafs
	for (i=0 ; i<3 ; i++)
	{
		bounds[0][i] = tree->mins[i] - SIDESPACE;
		bounds[1][i] = tree->maxs[i] + SIDESPACE;
		if ( bounds[0][i] >= bounds[1][i] ) {
			Error( "Backwards tree volume.\nThis usually means there are no structural brushes.\n" );
		}
	}

	tree->outside_node.planenum = PLANENUM_LEAF;
	tree->outside_node.brushlist = NULL;
	tree->outside_node.portals = NULL;
	tree->outside_node.opaque = qfalse;

	for (i=0 ; i<3 ; i++)
		for (j=0 ; j<2 ; j++)
		{
			n = j*3 + i;

			p = AllocPortal ();
			portals[n] = p;

			pl = &bplanes[n];
			memset (pl, 0, sizeof(*pl));
			if (j)
			{
				pl->normal[i] = -1;
				pl->dist = -bounds[j][i];
			}
			else
			{
				pl->normal[i] = 1;
				pl->dist = bounds[j][i];
			}
			p->plane = *pl;
			p->winding = BaseWindingForPlane (pl->normal, pl->dist);
			AddPortalToNodes (p, node, &tree->outside_node);
		}

		// clip the basewindings by all the other planes
		for (i=0 ; i<6 ; i++)
		{
			for (j=0 ; j<6 ; j++)
			{
				if (j == i)
					continue;
				ChopWindingInPlace (&portals[i]->winding, bplanes[j].normal, bplanes[j].dist, ON_EPSILON);
			}
		}
}

//===================================================

#define	BASE_WINDING_EPSILON	0.001
#define	SPLIT_WINDING_EPSILON	0.001

/*
================
BaseWindingForNode
================
*/
winding_t	*BaseWindingForNode (node_t *node)
{
	winding_t	*w;
	node_t		*n;
	plane_t		*plane;
	vec3_t		normal;
	vec_t		dist;

	w = BaseWindingForPlane (mapplanes[node->planenum].normal
		, mapplanes[node->planenum].dist);

	// clip by all the parents
	for (n=node->parent ; n && w ; )
	{
		plane = &mapplanes[n->planenum];

		if (n->children[0] == node)
		{	// take front
			ChopWindingInPlace (&w, plane->normal, plane->dist, BASE_WINDING_EPSILON);
		}
		else
		{	// take back
			Vec3Sub(vec3_origin, plane->normal, normal);
			dist = -plane->dist;
			ChopWindingInPlace (&w, normal, dist, BASE_WINDING_EPSILON);
		}
		node = n;
		n = n->parent;
	}

	return w;
}

//============================================================

/*
==================
MakeNodePortal

create the new portal by taking the full plane winding for the cutting plane
and clipping it by all of parents of this node
==================
*/
void MakeNodePortal (node_t *node)
{
	portal_t	*new_portal, *p;
	winding_t	*w;
	vec3_t		normal;
	float		dist;
	int			side;

	w = BaseWindingForNode (node);

	// clip the portal by all the other portals in the node
	for (p = node->portals ; p && w; p = p->next[side])
	{
		if (p->nodes[0] == node)
		{
			side = 0;
			Vec3Copy(p->plane.normal, normal);
			dist = p->plane.dist;
		}
		else if (p->nodes[1] == node)
		{
			side = 1;
			Vec3Sub(vec3_origin, p->plane.normal, normal);
			dist = -p->plane.dist;
		}
		else
		{
			side = -1;
			dist = 0;
			Error ("CutNodePortals_r: mislinked portal");
		}

		ChopWindingInPlace (&w, normal, dist, CLIP_EPSILON);
	}

	if (!w)
	{
		return;
	}

	if (WindingIsTiny (w))
	{
		c_tinyportals++;
		FreeWinding (w);
		return;
	}

	new_portal = AllocPortal ();
	new_portal->plane = mapplanes[node->planenum];
	new_portal->onnode = node;
	new_portal->winding = w;
	AddPortalToNodes (new_portal, node->children[0], node->children[1]);
}

/*
==============
SplitNodePortals

Move or split the portals that bound node so that the node's
children have portals instead of node.
==============
*/
void SplitNodePortals (node_t *node)
{
	portal_t	*p, *next_portal, *new_portal;
	node_t		*f, *b, *other_node;
	int			side;
	plane_t		*plane;
	winding_t	*frontwinding, *backwinding;

	plane = &mapplanes[node->planenum];
	f = node->children[0];
	b = node->children[1];

	for (p = node->portals ; p ; p = next_portal)
	{
		if (p->nodes[0] == node)
			side = 0;
		else if (p->nodes[1] == node)
			side = 1;
		else
		{
			side = -1;
			Error ("SplitNodePortals: mislinked portal");
		}
		next_portal = p->next[side];

		other_node = p->nodes[!side];
		RemovePortalFromNode (p, p->nodes[0]);
		RemovePortalFromNode (p, p->nodes[1]);

		//
		// cut the portal into two portals, one on each side of the cut plane
		//
		ClipWindingEpsilon (p->winding, plane->normal, plane->dist,
			SPLIT_WINDING_EPSILON, &frontwinding, &backwinding, qfalse);

		if (frontwinding && WindingIsTiny(frontwinding))
		{
			if (!f->tinyportals)
				Vec3Copy(frontwinding->pts[0], f->referencepoint);
			f->tinyportals++;
			if (!other_node->tinyportals)
				Vec3Copy(frontwinding->pts[0], other_node->referencepoint);
			other_node->tinyportals++;

			FreeWinding (frontwinding);
			frontwinding = NULL;
			c_tinyportals++;
		}

		if (backwinding && WindingIsTiny(backwinding))
		{
			if (!b->tinyportals)
				Vec3Copy(backwinding->pts[0], b->referencepoint);
			b->tinyportals++;
			if (!other_node->tinyportals)
				Vec3Copy(backwinding->pts[0], other_node->referencepoint);
			other_node->tinyportals++;

			FreeWinding (backwinding);
			backwinding = NULL;
			c_tinyportals++;
		}

		if (!frontwinding && !backwinding)
		{	// tiny windings on both sides
			continue;
		}

		if (!frontwinding)
		{
			FreeWinding (backwinding);
			if (side == 0)
				AddPortalToNodes (p, b, other_node);
			else
				AddPortalToNodes (p, other_node, b);
			continue;
		}
		if (!backwinding)
		{
			FreeWinding (frontwinding);
			if (side == 0)
				AddPortalToNodes (p, f, other_node);
			else
				AddPortalToNodes (p, other_node, f);
			continue;
		}

		// the winding is split
		new_portal = AllocPortal ();
		*new_portal = *p;
		new_portal->winding = backwinding;
		FreeWinding (p->winding);
		p->winding = frontwinding;

		if (side == 0)
		{
			AddPortalToNodes (p, f, other_node);
			AddPortalToNodes (new_portal, b, other_node);
		}
		else
		{
			AddPortalToNodes (p, other_node, f);
			AddPortalToNodes (new_portal, other_node, b);
		}
	}

	node->portals = NULL;
}

/*
================
CalcNodeBounds
================
*/
void CalcNodeBounds (node_t *node)
{
	portal_t	*p;
	int			s;
	int			i;

	// calc mins/maxs for both leafs and nodes
	ClearBounds (node->mins, node->maxs);
	for (p = node->portals ; p ; p = p->next[s])
	{
		s = (p->nodes[1] == node);
		for (i=0 ; i<p->winding->ptCount ; i++)
			AddPointToBounds (p->winding->pts[i], node->mins, node->maxs);
	}
}

/*
==================
MakeTreePortals_r
==================
*/
void MakeTreePortals_r (node_t *node)
{
	int		i;

	CalcNodeBounds (node);
	if (node->mins[0] >= node->maxs[0])
	{
		_printf ("WARNING: node without a volume\n");
		_printf("node has %d tiny portals\n", node->tinyportals);
		_printf("node reference point %1.2f %1.2f %1.2f\n", node->referencepoint[0],
			node->referencepoint[1],
			node->referencepoint[2]);
	}

	for (i=0 ; i<3 ; i++)
	{
		if (node->mins[i] < MIN_WORLD_COORD || node->maxs[i] > MAX_WORLD_COORD)
		{
			_printf ("WARNING: node with unbounded volume\n");
			break;
		}
	}
	if (node->planenum == PLANENUM_LEAF)
		return;

	MakeNodePortal (node);
	SplitNodePortals (node);

	MakeTreePortals_r (node->children[0]);
	MakeTreePortals_r (node->children[1]);
}

/*
==================
MakeTreePortals
==================
*/
void MakeTreePortals (tree_t *tree)
{
	qprintf( "----- MakeTreePortals-----\n");
	MakeHeadnodePortals (tree);
	MakeTreePortals_r (tree->headnode);
	qprintf("%6d tiny portals\n", c_tinyportals);
}

/*
=========================================================

FLOOD ENTITIES

=========================================================
*/

int		c_floodedleafs;

/*
=============
FloodPortals_r
=============
*/
static void FloodPortals_r (node_t *node, int dist) {
	portal_t	*p;
	int			s;

	if ( node->occupied ) {
		return;
	}

	if ( node->opaque == 1 ) {
		return;
	}

	c_floodedleafs++;
	node->occupied = dist;

	for (p=node->portals ; p ; p = p->next[s]) {
		s = (p->nodes[1] == node);
		FloodPortals_r (p->nodes[!s], dist+1);
	}
}

/*
=============
PlaceOccupant
=============
*/
static qboolean PlaceOccupant (node_t *headnode, vec3_t origin, entity_t *occupant)
{
	node_t	*node;
	vec_t	d;
	plane_t	*plane;

	// find the leaf to start in
	node = headnode;
	while (node->planenum != PLANENUM_LEAF)
	{
		plane = &mapplanes[node->planenum];
		d = Vec3Dot(origin, plane->normal) - plane->dist;
		if (d >= 0)
			node = node->children[0];
		else
			node = node->children[1];
	}

	if ( node->opaque == 1 )
		return qfalse;
	node->occupant = occupant;

	FloodPortals_r (node, 1);

	return qtrue;
}

/*
=============
FloodClassnameExcluded
=============
*/
static qboolean FloodClassnameExcluded(const char *classname)
{
	static const char *excludedClassnames[] = {
		"info_vehicle_node",
		"info_vehicle_node_rotate",
		"script_model",
		"script_origin",
		"script_vehicle",
		"misc_prefab",
		"script_struct"
	};
	unsigned int i;

	for (i = 0; i < sizeof(excludedClassnames) / sizeof(excludedClassnames[0]); i++)
		if (!strcmp(classname, excludedClassnames[i]))
			return qtrue;
	return qfalse;
}

/*
=============
FloodEntities

Marks all nodes that can be reached by entites
=============
*/
qboolean FloodEntities( tree_t *tree ) {
	int		i;
	vec3_t	origin;
	const char	*cl;
	qboolean	inside;
	node_t *headnode;

	headnode = tree->headnode;
	qprintf ("--- FloodEntities---\n");
	inside = qfalse;
	tree->outside_node.occupied = 0;

	c_floodedleafs = 0;
	for (i=1 ; i<num_entities ; i++)
	{
		GetVectorForKey (&entities[i], "origin", origin);
		if (Vec3Compare( origin, vec3_origin ))
			continue;

		cl = ValueForKey (&entities[i], "classname");
		if (FloodClassnameExcluded(cl))
			continue;

		origin[2] += 1;	// so objects on floor are ok

		if (PlaceOccupant (headnode, origin, &entities[i]))
			inside = qtrue;
	}

	qprintf("%5i flooded leafs\n", c_floodedleafs );

	if (!inside)
	{
		qprintf ("no entities in open-- no filling\n");
	}
	else if (tree->outside_node.occupied)
	{
		qprintf ("entity reached from outside-- no filling\n");
	}

	return (qboolean)(inside && !tree->outside_node.occupied);
}

/*
=========================================================

FLOOD AREAS

=========================================================
*/

int		c_areas;

/*
=============
FloodAreas_r
=============
*/
void FloodAreas_r (node_t *node)
{
	portal_t	*p;
	int			s;

	if (node->area != -1) {
		return;		// allready got it
	}
	if ( node->cluster == -1 ) {
		return;
	}

	node->area = c_areas;

	for (p=node->portals ; p ; p = p->next[s])
	{
		s = (p->nodes[1] == node);

		if ( !Portal_Passable(p) )
			continue;

		FloodAreas_r (p->nodes[!s]);
	}
}

/*
=============
FindAreas_r

Just decend the tree, and for each node that hasn't had an
area set, flood fill out from there
=============
*/
void FindAreas_r (node_t *node)
{
	if (node->planenum != PLANENUM_LEAF)
	{
		FindAreas_r (node->children[0]);
		FindAreas_r (node->children[1]);
		return;
	}

	if (node->opaque == 1)
		return;

	if (node->area != -1)
		return;		// allready got it

	FloodAreas_r (node);
	c_areas++;
}

/*
=============
CheckAreas_r
=============
*/
static void CheckAreas_r (node_t *node)
{
	if (node->planenum != PLANENUM_LEAF)
	{
		CheckAreas_r (node->children[0]);
		CheckAreas_r (node->children[1]);
		return;
	}

	if (node->opaque == 1)
		return;

	assert( node->cluster == -1 || node->area != -1 );
}

/*
=============
FloodAreas

Mark each leaf with an area, bounded by CONTENTS_AREAPORTAL
=============
*/
void FloodAreas (tree_t *tree)
{
	qprintf ("--- FloodAreas---\n");
	FindAreas_r( tree->headnode );

	// check for areaportal brushes that don't touch two areas
	CheckAreas_r( tree->headnode );

	qprintf ("%5i areas\n", c_areas);
}

//======================================================

int		c_outside;
int		c_inside;
int		c_solid;

/*
=============
FillOutside_r
=============
*/
void FillOutside_r (node_t *node)
{
	if (node->planenum != PLANENUM_LEAF)
	{
		FillOutside_r (node->children[0]);
		FillOutside_r (node->children[1]);
		if (node->children[0]->opaque == node->children[1]->opaque)
			node->opaque = node->children[0]->opaque;
		else
			node->opaque = 2;
		return;
	}

	// anything not reachable by an entity
	// can be filled away
	if (!node->occupied) {
		if ( node->opaque != 1 ) {
			c_outside++;
			node->opaque = qtrue;
		} else {
			c_solid++;
		}
	} else {
		c_inside++;
	}

}

/*
=============
FillOutside

Fill all nodes that can't be reached by entities
=============
*/
void FillOutside (node_t *headnode)
{
	c_outside = 0;
	c_inside = 0;
	c_solid = 0;
	qprintf ("--- FillOutside---\n");
	FillOutside_r (headnode);
	qprintf ("%5i solid leafs\n", c_solid);
	qprintf ("%5i leafs filled\n", c_outside);
	qprintf ("%5i inside leafs\n", c_inside);
}

//==============================================================
typedef struct cellPortal_s {
	side_t *side;
	node_t *oppositenode;
	struct cellPortal_s *next;
} cellPortal_t;
cellPortal_t *cell_portals[MAX_MAP_CELLS];
extern int numPortalVerts, numCells;
extern vec3_t dportalVerts[];
extern DiskGfxCell dcells[];
extern DiskGfxPortal dportals[];
extern int numPortals;
extern int numCullGroups, numCullGroupIndexes;
extern int cullGroupIndexes[];
unsigned char cellCullGroupBits[MAX_MAP_CELLS * MAX_MAP_CULLGROUPS / 8];	// one bit per (cell, cull group)

qboolean debugPortals = qfalse;
static int s_portalErrorCount = 0;

void PortalLeakFile( tree_t *tree, portal_t *portal );
void PrintWindingMapError( int type, winding_t *w, int mapIndex, int entitynum, int brushnum, const char *fmt, ... );

static void AddLeafCellPortals_r( node_t *node );
static void EmitCellPortals( void );

/*
=============
PrintPortalWarning
=============
*/
static void PrintPortalWarning( const char *message, winding_t *w, bspbrush_t *brush ) {
	PrintWindingMapError( 0, w, brush->mapInfoIndex, brush->entitynum, brush->brushnum, "%s", message );
}

/*
=============
SnapPortalNormal
=============
*/
static void SnapPortalNormal( vec3_t normal ) {
	int i;
	float epsilon = 0.00001f;

	for ( i = 0; i < 3; i++ ) {
		if ( normal[i] < epsilon && normal[i] > -epsilon ) {
			normal[i] = 0;
		} else if ( 1.0 - epsilon < normal[i] ) {
			normal[i] = 1;
		} else if ( -1.0 + epsilon > normal[i] ) {
			normal[i] = -1;
		}
	}
	Vec3Normalize( normal );
}

/*
=============
AssignPortalFace
=============
*/
static void AssignPortalFace( portal_t *portal, winding_t *w, bspbrush_t *realPortalBrush, side_t *realPortalFace ) {
	int			i, lastVertIndex;
	vec3_t		edge;
	vec4_t		plane;
	winding_t	*front, *back;
	portal_t	*newPortal;

	assert( realPortalFace );
	assert( realPortalBrush );

	if ( portal->manualPortalFace ) {
		if ( portal->manualPortalFace == realPortalFace ) {
			assert( portal->manualPortalBrush == realPortalBrush );
			return;
		}
		PrintPortalWarning( "first overlapping portal", realPortalFace->winding, realPortalBrush );
		PrintPortalWarning( "second overlapping portal", portal->manualPortalFace->winding, portal->manualPortalBrush );
		return;
	}
	assert( portal->manualPortalFace == NULL );
	assert( portal->manualPortalBrush == NULL );

	for ( lastVertIndex = w->ptCount - 1, i = 0; i < w->ptCount; lastVertIndex = i, i++ ) {
		Vec3Sub( w->pts[i], w->pts[lastVertIndex], edge );
		if ( Vec3LengthSq( edge ) < 0.1f ) {
			continue;
		}
		Vec3Cross( portal->plane.normal, edge, plane );
		Vec3Normalize( plane );
		SnapPortalNormal( plane );
		plane[3] = Vec3Dot( plane, w->pts[i] );
		ClipWindingEpsilon( portal->winding, plane, plane[3], CLIP_EPSILON, &front, &back, qfalse );
		if ( !back ) {
			assert( front );
			FreeWinding( front );
		} else {
			if ( front ) {
				newPortal = AllocPortal();
				newPortal->plane = portal->plane;
				newPortal->onnode = portal->onnode;
				newPortal->winding = front;
				newPortal->manualPortalFace = NULL;
				newPortal->manualPortalBrush = NULL;
				AddPortalToNodes( newPortal, portal->nodes[0], portal->nodes[1] );
			}
			FreeWinding( portal->winding );
			portal->winding = back;
		}
	}

	portal->manualPortalFace = realPortalFace;
	portal->manualPortalBrush = realPortalBrush;
	realPortalFace->portalIgnored = qfalse;
}

/*
=============
AssignPortalBrushSide_r
=============
*/
static void AssignPortalBrushSide_r( side_t *side, bspbrush_t *brush, const vec4_t *sidePlanes, node_t *node, tree_t *tree ) {
	portal_t	*p;
	plane_t		*plane;
	winding_t	*w;
	int			s, sideResult, i, j;

	if ( node->planenum != PLANENUM_LEAF ) {
		plane = &mapplanes[node->planenum];
		sideResult = WindingOnPlaneSide( side->winding, plane->normal, plane->dist );
		if ( sideResult != SIDE_BACK ) {
			AssignPortalBrushSide_r( side, brush, sidePlanes, node->children[0], tree );
		}
		if ( sideResult != SIDE_FRONT ) {
			AssignPortalBrushSide_r( side, brush, sidePlanes, node->children[1], tree );
		}
		return;
	}

	if ( node->opaque == 1 ) {
		return;
	}
	plane = &mapplanes[side->planenum];
	for ( p = node->portals; p; p = p->next[s] ) {
		s = ( p->nodes[1] == node );
		if ( p->nodes[0]->opaque == 1 || p->nodes[1]->opaque == 1 ) {
			continue;
		}
		if ( WindingIsTiny( p->winding ) ) {
			continue;
		}
		if ( WindingOnPlaneSide( p->winding, plane->normal, plane->dist ) != SIDE_ON ) {
			continue;
		}
		w = CopyWinding( p->winding );
		for ( i = 0; i < side->visibleHull->ptCount && w; i++ ) {
			ChopWindingInPlace( &w, (float *)sidePlanes[i], sidePlanes[i][3], CLIP_EPSILON );
		}
		if ( w ) {
			for ( j = 0; j < w->ptCount; j++ ) {
				SnapPointToPlanes( sidePlanes, side->visibleHull->ptCount, w->pts[j], 1.0f, CLIP_EPSILON );
			}
			AssignPortalFace( p, w, brush, side );
			FreeWinding( w );
		}
	}
}

/*
=============
AssignPortalBrushSides
=============
*/
static void AssignPortalBrushSides( bspbrush_t *brushList, tree_t *tree ) {
	bspbrush_t	*b;
	side_t		*sd;
	winding_t	*w;
	vec4_t		sidePlanes[MAX_POINTS_ON_WINDING];
	vec3_t		edge;
	int			i, j;

	for ( b = brushList; b; b = b->next ) {
		for ( i = 0; i < b->sideCount; i++ ) {
			sd = &b->sides[i];
			if ( !( sd->surfaceFlags & SURF_PORTAL ) ) {
				continue;
			}
			w = sd->visibleHull;
			if ( !w ) {
				continue;
			}
			for ( j = 0; j < w->ptCount; j++ ) {
				Vec3Sub( w->pts[(j + 1) % w->ptCount], w->pts[j], edge );
				Vec3Cross( edge, mapplanes[sd->planenum].normal, sidePlanes[j] );
				Vec3Normalize( sidePlanes[j] );
				sidePlanes[j][3] = Vec3Dot( sidePlanes[j], w->pts[j] );
			}
			sd->portalIgnored = qtrue;
			AssignPortalBrushSide_r( sd, b, sidePlanes, tree->headnode, tree );
			if ( sd->portalIgnored ) {
				PrintPortalWarning( "portal is not at a BSP split, is floating, or is next to a solid brush", sd->visibleHull, b );
			}
			sd->cellOnPortalSide[0] = CELLNUM_UNKNOWN;
			sd->cellOnPortalSide[1] = CELLNUM_UNKNOWN;
			sd->portalBrush = b;
		}
	}
}

/*
=============
InitNodeCells_r
=============
*/
static void InitNodeCells_r( node_t *node ) {
	node->cellnum = node->opaque == 1 ? CELLNUM_SOLID : CELLNUM_UNKNOWN;
	node->occupied = 0x7fffffff;
	if ( node->planenum != PLANENUM_LEAF ) {
		assert( node->children[0]->parent == node );
		assert( node->children[1]->parent == node );
		InitNodeCells_r( node->children[0] );
		InitNodeCells_r( node->children[1] );
	}
}

/*
=============
FloodOutsideCells_r
=============
*/
static void FloodOutsideCells_r( node_t *node ) {
	portal_t *p;
	int s;

	if (node->cellnum == -1 || node->opaque == 1)
		return;
	node->opaque = qtrue;
	node->cellnum = -1;
	for (p = node->portals; p; p = p->next[s]) {
		s = (p->nodes[1] == node);
		if (!p->manualPortalFace)
			FloodOutsideCells_r(p->nodes[!s]);
	}
}

/*
=============
FloodCell_r
=============
*/
static void FloodCell_r( node_t *node, int dist, tree_t *tree ) {
	portal_t *p;
	int s, i;

	if ( node->cellnum == numCells || node->opaque == 1 ) {
		return;
	}
	assert( node->cellnum == CELLNUM_UNKNOWN );
	node->cellnum = numCells;
	for ( i = 0; i < 3; i++ ) {
		if ( dcells[node->cellnum].mins[i] > node->mins[i] ) {
			dcells[node->cellnum].mins[i] = node->mins[i];
		}
		if ( dcells[node->cellnum].maxs[i] < node->maxs[i] ) {
			dcells[node->cellnum].maxs[i] = node->maxs[i];
		}
	}
	for ( p = node->portals; p; p = p->next[s] ) {
		s = ( p->nodes[1] == node );
		if ( WindingIsTiny( p->winding ) ) {
			continue;
		}
		if ( !p->manualPortalFace ) {
			FloodCell_r( p->nodes[!s], dist + 1, tree );
		} else if ( p->nodes[!s]->cellnum == node->cellnum ) {
			PortalLeakFile( tree, p );
		}
	}
}

/*
=============
AssignBspCells
=============
*/
static void AssignBspCells( node_t *node, tree_t *tree ) {
	if ( node->planenum != PLANENUM_LEAF ) {
		AssignBspCells( node->children[0], tree );
		AssignBspCells( node->children[1], tree );
		return;
	}
	if ( node->cellnum == CELLNUM_UNKNOWN && node->opaque != 1 ) {
		ClearBounds( dcells[numCells].mins, dcells[numCells].maxs );
		FloodCell_r( node, 1, tree );
		numCells++;
	}
}

/*
=============
IgnoreSameCellPortals_r
=============
*/
static void IgnoreSameCellPortals_r( node_t *node ) {
	portal_t *p;
	int s;

	if ( node->planenum != PLANENUM_LEAF ) {
		IgnoreSameCellPortals_r( node->children[0] );
		IgnoreSameCellPortals_r( node->children[1] );
		return;
	}
	if ( node->opaque == 1 ) {
		return;
	}
	assert( node->cellnum != CELLNUM_UNKNOWN );
	for ( p = node->portals; p; p = p->next[s] ) {
		s = ( p->nodes[1] == node );
		if ( !p->manualPortalFace )
			continue;
		if ( p->nodes[0]->cellnum != p->nodes[1]->cellnum )
			continue;
		if ( !p->manualPortalFace->portalIgnored ) {
			p->manualPortalFace->portalIgnored = qtrue;
			PrintPortalWarning( "portal has the same cell on both sides, portal ignored", p->manualPortalFace->visibleHull, p->manualPortalBrush );
		}
	}
}

/*
=============
AddCellPortal
=============
*/
static void AddCellPortal( portal_t *p, int s, int cell ) {
	cellPortal_t *cp;
	for ( cp = cell_portals[cell]; cp; cp = cp->next ) {
		if ( cp->side == p->manualPortalFace )
			return;
	}
	cp = (cellPortal_t *)malloc( sizeof( *cp ) );
	cp->side = p->manualPortalFace;
	cp->oppositenode = p->nodes[!s];
	cp->next = cell_portals[cell];
	cell_portals[cell] = cp;
	dcells[cell].portalCount++;
	assert( p->nodes[0]->cellnum != CELLNUM_UNKNOWN );
	assert( p->nodes[1]->cellnum != CELLNUM_UNKNOWN );
	if ( p->manualPortalFace->cellOnPortalSide[0] == CELLNUM_UNKNOWN ) {
		assert( p->manualPortalFace->cellOnPortalSide[1] == CELLNUM_UNKNOWN );
		p->manualPortalFace->cellOnPortalSide[0] = p->nodes[0]->cellnum;
		p->manualPortalFace->cellOnPortalSide[1] = p->nodes[1]->cellnum;
	} else {
		assert( p->manualPortalFace->cellOnPortalSide[1] != CELLNUM_UNKNOWN );
		if ( p->manualPortalFace->cellOnPortalSide[0] != p->nodes[0]->cellnum
			|| p->manualPortalFace->cellOnPortalSide[1] != p->nodes[1]->cellnum ) {
			PrintPortalWarning( "portal sees into two cells (aka portal t-junction)", p->manualPortalFace->winding, p->manualPortalBrush );
			s_portalErrorCount++;
		}
	}
}

/*
=============
AddLeafCellPortals_r
=============
*/
static void AddLeafCellPortals_r( node_t *node ) {
	portal_t *p;
	int s;
	if ( node->planenum != PLANENUM_LEAF ) {
		AddLeafCellPortals_r( node->children[0] );
		AddLeafCellPortals_r( node->children[1] );
		return;
	}
	if ( node->opaque == 1 )
		return;
	assert( node->cellnum >= 0 );
	for ( p = node->portals; p; p = p->next[s] ) {
		s = ( p->nodes[1] == node );
		if ( !p->manualPortalFace )
			continue;
		if ( p->manualPortalFace->portalIgnored )
			continue;
		AddCellPortal( p, s, node->cellnum );
	}
}

/*
=============
LeafBoundaryPlaneOrientation
=============
*/
static int LeafBoundaryPlaneOrientation( int planenum, node_t *leaf, float epsilon ) {
	portal_t *p;
	int s, i;
	float d;
	plane_t *plane;

	plane = &mapplanes[planenum];
	for (p = leaf->portals; p; p = p->next[s]) {
		s = (p->nodes[1] == leaf);
		for (i = 0; i < p->winding->ptCount; i++) {
			d = Vec3Dot( p->winding->pts[i], plane->normal ) - plane->dist;
			if (d < -epsilon)
				return planenum;
			else if (d > epsilon)
				return planenum ^ 1;
		}
	}
	return -1;
}

/*
=============
CellPortalPlaneForLeaf
=============
*/
static int CellPortalPlaneForLeaf( side_t *side, node_t *leaf ) {
	float epsilon;
	vec3_t c;
	int result;

	for (epsilon = 0.125f; epsilon > 0.0005f; epsilon *= 0.5) {
		result = LeafBoundaryPlaneOrientation(side->planenum, leaf, epsilon);
		if (result != -1)
			return result;
	}
	WindingCenter(side->winding, c);
	Error("couldn't determine plane for portal; shouldn't happen unless there is a bsp leaf with no volume\nportal center = (%g %g %g)\n", c[0], c[1], c[2]);
	return -1;
}

/*
=============
EmitCellPortals
=============
*/
static void EmitCellPortals( void ) {
	int cellIndex, i, dportalNum, bit;
	unsigned vertIndex;
	cellPortal_t *ref;
	winding_t *w;
	numPortals = 0;
	numCullGroupIndexes = 0;
	for ( cellIndex = 0; cellIndex < numCells; cellIndex++ ) {
		dcells[cellIndex].firstPortal = numPortals;
		for ( ref = cell_portals[cellIndex]; ref; ref = ref->next ) {
			w = ref->side->visibleHull;
			RemoveColinearPoints( w );
			dportalNum = numPortals++;
			if ( ref->oppositenode->cellnum == CELLNUM_SOLID ) {
				PrintPortalWarning( "portal is flush against only solid geometry", ref->side->winding, ref->side->portalBrush );
				s_portalErrorCount++;
			} else {
				bcassert( ref->oppositenode->cellnum, numCells );
			}
			dportals[dportalNum].planeIndex = CellPortalPlaneForLeaf( ref->side, ref->oppositenode ) ^ 1;
			dportals[dportalNum].cellIndex = ref->oppositenode->cellnum;
			dportals[dportalNum].firstPortalVertex = numPortalVerts;
			dportals[dportalNum].portalVertexCount = w->ptCount;
			mapplanes[dportals[dportalNum].planeIndex].used = qtrue;
			if ( dportals[dportalNum].planeIndex == ref->side->planenum ) {
				for ( vertIndex = 0; vertIndex < w->ptCount; vertIndex++ ) {
					Vec3Copy( w->pts[vertIndex], dportalVerts[numPortalVerts] );
					numPortalVerts++;
				}
			} else {
				for ( i = w->ptCount - 1; i >= 0; i-- ) {
					Vec3Copy( w->pts[i], dportalVerts[numPortalVerts] );
					numPortalVerts++;
				}
			}
		}
		dcells[cellIndex].firstCullGroup = numCullGroupIndexes;
		dcells[cellIndex].cullGroupCount = 0;
		for ( i = 0; i < numCullGroups; i++ ) {
			bit = (cellIndex << 11) + i;
			if ( cellCullGroupBits[bit >> 3] & (1 << (bit & 7)) ) {
				cullGroupIndexes[numCullGroupIndexes++] = i;
				dcells[cellIndex].cullGroupCount++;
			}
		}
	}
}

/*
=============
EmitCellPortalsAndOccluders
=============
*/
void EmitCellPortalsAndOccluders( entity_t *entity, node_t *headnode ) {
	memset( cell_portals, 0, sizeof( cell_portals ) );
	assert( s_portalErrorCount == 0 );
	AddLeafCellPortals_r( headnode );
	EmitCellPortals();
	if ( s_portalErrorCount )
		Error( "aborting due to %i bad portals", s_portalErrorCount );
}

/*
=============
RemapPortalPlanes
=============
*/
void RemapPortalPlanes( const int *planeMap ) {
	int i;

	assert( planeMap );

	for ( i = 0; i < numPortals; i++ ) {
		assert( dportals[i].planeIndex >= 0 && dportals[i].planeIndex < nummapplanes );
		assert( planeMap[dportals[i].planeIndex] >= 0 && planeMap[dportals[i].planeIndex] < numplanes );
		dportals[i].planeIndex = planeMap[dportals[i].planeIndex];
	}
}

/*
=============
PropagateNodeCells_r
=============
*/
static int PropagateNodeCells_r( node_t *node ) {
	int cell, otherCell;
	if (node->planenum != PLANENUM_LEAF) {
		cell = PropagateNodeCells_r(node->children[0]);
		otherCell = PropagateNodeCells_r(node->children[1]);
		if (cell == otherCell) {
			node->cellnum = cell;
		} else {
			node->cellnum = -2;
		}
	}
	return node->cellnum;
}

/*
=============
PortalizeNode
=============
*/
static void PortalizeNode( tree_t *tree, int skipBuild ) {
	numCells = 0;
	InitNodeCells_r( tree->headnode );
	if ( !skipBuild ) {
		tree->outside_node.cellnum = CELLNUM_UNKNOWN;
		FloodOutsideCells_r( &tree->outside_node );
	}
	AssignBspCells( tree->headnode, tree );
	IgnoreSameCellPortals_r( tree->headnode );
	PropagateNodeCells_r( tree->headnode );
	if ( !numCells ) {
		Error( "no cells in map; map is probably empty or has no structural brushes\n" );
	}
	qprintf( "%5i unique cells\n", numCells );
}

/*
=============
WriteDebugPortalFace
=============
*/
static void WriteDebugPortalFace( vec3_t points[3], const char *material, FILE *f ) {
	int i;

	for ( i = 0; i < 3; i++ ) {
		fprintf( f, "( %g %g %g ) ", points[i][0], points[i][1], points[i][2] );
	}
	fprintf( f, "%s %i %i 0 0.25 0.25 0 0\n", material, rand() & 63, rand() & 63 );
}

/*
=============
WriteDebugPortalBrush
=============
*/
static void WriteDebugPortalBrush( winding_t *w, const vec3_t normal, const char *material, FILE *f ) {
	vec3_t	points[3];
	vec3_t	normalOffset;
	int		i;

	Vec3Scale( normal, 1.0f, normalOffset );
	fprintf( f, "{\n" );
	Vec3Copy( w->pts[2], points[0] );
	Vec3Copy( w->pts[1], points[1] );
	Vec3Copy( w->pts[0], points[2] );
	WriteDebugPortalFace( points, material, f );
	for ( i = 0; i < w->ptCount; i++ ) {
		Vec3Copy( w->pts[i], points[0] );
		Vec3Copy( w->pts[( i + 1 ) % w->ptCount], points[1] );
		Vec3Add( w->pts[i], normalOffset, points[2] );
		WriteDebugPortalFace( points, "portal_nodraw", f );
	}
	Vec3Add( w->pts[0], normalOffset, points[0] );
	Vec3Add( w->pts[1], normalOffset, points[1] );
	Vec3Add( w->pts[2], normalOffset, points[2] );
	WriteDebugPortalFace( points, "portal_nodraw", f );
	fprintf( f, "}\n" );
}

/*
=============
WritePortalDebugMap_r
=============
*/
static void WritePortalDebugMap_r( node_t *node, FILE *f ) {
	portal_t	*p;
	int			s;
	const char	*material;

	if ( node->planenum != PLANENUM_LEAF ) {
		WritePortalDebugMap_r( node->children[0], f );
		WritePortalDebugMap_r( node->children[1], f );
		return;
	}
	for ( p = node->portals; p; p = p->next[s] ) {
		s = ( p->nodes[1] == node );
		if ( !s ) {
			if ( p->manualPortalFace ) {
				material = "portal";
			} else if ( p->nodes[0]->opaque == 1 || p->nodes[1]->opaque == 1 ) {
				material = "portal_debug_solid";
			} else {
				material = "portal_debug_trans";
			}
			WriteDebugPortalBrush( p->winding, p->plane.normal, material, f );
		}
	}
}

/*
=============
WritePortalDebugMap
=============
*/
static void WritePortalDebugMap( tree_t *tree ) {
	char		filename[1024];
	FILE		*f;

	assert( tree );

	sprintf( filename, "%s_portals.map", source );
	f = fopen( filename, "w" );
	if ( !f ) {
		return;
	}
	fprintf( f, "iwmap %i\n{\n\"classname\" \"worldspawn\"\n", 4 );
	WritePortalDebugMap_r( tree->headnode, f );
	fprintf( f, "}\n" );
	fclose( f );
}

/*
=============
BuildPortalsAndCells
=============
*/
void BuildPortalsAndCells( bspbrush_t *brushList, tree_t *tree, int skipBuild ) {
	qprintf( "----- Building Portals and Cells-----\n" );
	AssignPortalBrushSides( brushList, tree );
	PortalizeNode( tree, skipBuild );
	if ( debugPortals ) {
		WritePortalDebugMap( tree );
	}
}
