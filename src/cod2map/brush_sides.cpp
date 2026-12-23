/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "../common/cmdlib.h"
#include "../common/mathlib.h"
#include "../common/q_shared.h"
#include "../src/universal/com_math.h"
#include "../src/universal/com_vector.h"
#include "../src/universal/assertive.h"
#include "../src/universal/aabbtree.h"
#include "qbsp.h"
#include "../common/winding_list.h"
#include <new>

struct BrushSideTreeNode
{
	bspbrush_t **brushes;
	unsigned int brushCount;
	BrushSideTreeNode *children;
	unsigned int childCount;
	vec3_t mins;
	vec3_t maxs;
};

struct BrushSideGlobals
{
	bool isTreeInitialized;
	bool hasOpaqueBrushes;
	bspbrush_t **opaqueBrushes;
	BrushSideTreeNode *nodes;
	int clipCount;
};

struct WindingBrushClipWork
{
	vec4_t plane;
	HullWindingNode *fragments;
	const mapDrawSurface_t *skipSurface;
};

static BrushSideGlobals brushSideGlob;
// Debug check: skip the clip with this ordinal.
static const int BRUSH_CLIP_SKIP_ORDINAL = 2543;

/*
=============
InitBrushSideTree
=============
*/
void InitBrushSideTree( const entity_t *entity );
static void SetBrushSideTreeBounds_r( BrushSideTreeNode *node );
static bool BrushIsOpaque( const bspbrush_t *brush );
void ShutdownBrushSideTree( void );
static HullWindingNode **ClipWindingFragmentAgainstOpaqueBrush( HullWindingNode **fragment, const vec3_t normal, bspbrush_t *opaqueBrush );
static void ClipWindingAgainstOpaqueBrush( bspbrush_t *opaqueBrush, void *context );
static void ClipBrushSidesAgainstOpaqueBrush( bspbrush_t *opaqueBrush, void *context );
static void ForEachOpaqueBrushInBounds( BrushSideTreeNode *node, const vec3_t mins, const vec3_t maxs, void *context, void (*callback)( bspbrush_t *brush, void *context ) );
static void ForEachOpaqueBrushInBounds_r( BrushSideTreeNode *node, const vec3_t mins, const vec3_t maxs, void *context, void (*callback)( bspbrush_t *brush, void *context ) );
void CreateBrushSideDrawSurfs( const entity_t *entity );
void CopyBrushSideWindings( const entity_t *entity );
void ClipEntityBrushSides( const entity_t *entity );
static void ClipBrushSides( bspbrush_t *brush );
HullWindingNode *ClipWindingToOpaqueBrushes( winding_t *w, const mapDrawSurface_t *skipSurface );
winding_t *ClipWindingHullToOpaqueBrushes( winding_t *w, const mapDrawSurface_t *skipSurface, const vec3_t normal );
bool WindingHasUnoccludedFragment( winding_t *w );

static void SetBrushSideTreeBounds_r( BrushSideTreeNode *node )
{
	unsigned int brushIndex;

	ClearBounds( node->mins, node->maxs );
	if ( node->childCount )
	{
		for ( unsigned int childIndex = 0; childIndex < node->childCount; childIndex++ )
		{
			SetBrushSideTreeBounds_r( &node->children[childIndex] );
			ExpandBounds( node->children[childIndex].mins, node->children[childIndex].maxs, node->mins, node->maxs );
		}
	}
	else
	{
		for ( brushIndex = 0; brushIndex < node->brushCount; brushIndex++ )
			ExpandBounds( node->brushes[brushIndex]->mins, node->brushes[brushIndex]->maxs, node->mins, node->maxs );
	}
}

static bool BrushIsOpaque( const bspbrush_t *brush )
{
	if ( !brush->isOpaque )
		return false;
	return true;
}

void InitBrushSideTree( const entity_t *entity )
{
	GenericAabbTreeOptions build;
	bspbrush_t *p;
	int opaqueBrushCount;
	int brushIndex;
	int nodeCount;
	unsigned int nodeIndex;

	assert( !brushSideGlob.isTreeInitialized );
	brushSideGlob.isTreeInitialized = true;
	opaqueBrushCount = 0;
	for ( p = entity->brushes; p; p = p->next )
	{
		if ( BrushIsOpaque( p ) )
			opaqueBrushCount++;
	}
	if ( !opaqueBrushCount )
	{
		brushSideGlob.hasOpaqueBrushes = false;
		return;
	}
	brushSideGlob.opaqueBrushes = new (std::nothrow) bspbrush_t *[opaqueBrushCount];
	build.items = brushSideGlob.opaqueBrushes;
	build.itemCount = opaqueBrushCount;
	build.itemSize = sizeof( brushSideGlob.opaqueBrushes[0] );
	build.reorderBounds = false;
	build.mins = new (std::nothrow) vec3_t[build.itemCount];
	build.maxs = new (std::nothrow) vec3_t[build.itemCount];
	build.maxNodes = (build.itemCount - 1) / 2 + 1;
	build.nodes = new (std::nothrow) GenericAabbTree[build.maxNodes];
	build.minItemsPerLeaf = 4;
	build.maxLeafItems = 8;
	if ( !build.items || !build.mins || !build.maxs || !build.nodes )
		Error( "Out of memory" );
	brushIndex = 0;
	for ( p = entity->brushes; p; p = p->next )
	{
		if ( BrushIsOpaque( p ) )
		{
			brushSideGlob.opaqueBrushes[brushIndex] = p;
			Vec3Copy( p->mins, build.mins[brushIndex] );
			Vec3Copy( p->maxs, build.maxs[brushIndex] );
			brushIndex++;
		}
	}
	sanityCheckMsg( brushIndex == opaqueBrushCount, "%i, %i", brushIndex, opaqueBrushCount );
	nodeCount = BuildAabbTree( &build );
	delete[] build.mins;
	delete[] build.maxs;
	brushSideGlob.nodes = new (std::nothrow) BrushSideTreeNode[nodeCount];
	if ( !brushSideGlob.nodes )
		Error( "Out of memory" );
	for ( nodeIndex = 0; nodeIndex < nodeCount; nodeIndex++ )
	{
		brushSideGlob.nodes[nodeIndex].brushes = &brushSideGlob.opaqueBrushes[build.nodes[nodeIndex].firstItem];
		brushSideGlob.nodes[nodeIndex].brushCount = build.nodes[nodeIndex].itemCount;
		brushSideGlob.nodes[nodeIndex].childCount = build.nodes[nodeIndex].childCount;
		if ( build.nodes[nodeIndex].childCount )
			brushSideGlob.nodes[nodeIndex].children = &brushSideGlob.nodes[build.nodes[nodeIndex].firstChild];
		else
			brushSideGlob.nodes[nodeIndex].children = NULL;
	}
	SetBrushSideTreeBounds_r( brushSideGlob.nodes );
	brushSideGlob.hasOpaqueBrushes = true;
}

void ShutdownBrushSideTree( void )
{
	assert( brushSideGlob.isTreeInitialized );
	brushSideGlob.isTreeInitialized = false;
	if ( brushSideGlob.hasOpaqueBrushes )
	{
		delete[] brushSideGlob.opaqueBrushes;
		delete[] brushSideGlob.nodes;
	}
}

static HullWindingNode **ClipWindingFragmentAgainstOpaqueBrush( HullWindingNode **fragment, const vec3_t normal, bspbrush_t *opaqueBrush )
{
	HullWindingNode *out;
	plane_t *splitPlanes[MAX_BRUSH_SIDES];
	unsigned int len;
	unsigned int sideIndex;
	plane_t *plane;
	int keep;
	winding_t *front;
	winding_t *back;
	HullWindingNode *split;

	assert( opaqueBrush->sideCount <= MAX_BRUSH_SIDES );
	out = *fragment;
	len = 0;
	for ( sideIndex = 0; sideIndex < opaqueBrush->sideCount; sideIndex++ )
	{
		plane = &mapplanes[opaqueBrush->sides[sideIndex].planenum];
		keep = WindingOnPlaneSide( out->winding, plane->normal, plane->dist );
		if ( keep == SIDE_CROSS )
			splitPlanes[len++] = plane;
		else if ( keep == SIDE_FRONT || (keep == SIDE_ON && Vec3Dot( plane->normal, normal ) >= 0) )
			return &out->next;
	}
	brushSideGlob.clipCount++;
	if ( brushSideGlob.clipCount == BRUSH_CLIP_SKIP_ORDINAL )
		return &out->next;
	unsigned int depth = len;
	while ( depth )
	{
		plane = splitPlanes[--depth];
		keep = ClipWindingEpsilonInPlace( out->winding, plane->normal, plane->dist, ON_EPSILON, &front, &back );
		if ( keep == SIDE_BACK )
			continue;
		if ( keep != SIDE_CROSS )
			return &out->next;
		FreeWinding( out->winding );
		out->winding = back;
		split = AllocWindingListNode();
		split->winding = front;
		split->next = out;
		*fragment = split;
		fragment = &split->next;
	}
	*fragment = out->next;
	FreeWinding( out->winding );
	FreeWindingListNode( out );
	return fragment;
}

static void ClipWindingAgainstOpaqueBrush( bspbrush_t *opaqueBrush, void *context )
{
	WindingBrushClipWork *work;
	HullWindingNode **fragment;

	assert( opaqueBrush->isOpaque );
	work = (WindingBrushClipWork *)context;
	if ( work->skipSurface && opaqueBrush->mapInfoIndex == work->skipSurface->mapName && opaqueBrush->brushnum == work->skipSurface->brushnum && opaqueBrush->entitynum == work->skipSurface->entitynum )
		return;
	if ( opaqueBrush->detail )
		return;
	fragment = &work->fragments;
	while ( *fragment )
		fragment = ClipWindingFragmentAgainstOpaqueBrush( fragment, work->plane, opaqueBrush );
}

static void ClipBrushSidesAgainstOpaqueBrush( bspbrush_t *opaqueBrush, void *context )
{
	bspbrush_t *brush;
	unsigned int sideIndex;
	HullWindingNode **link;
	plane_t *pl;

	assert( opaqueBrush->isOpaque );
	brush = (bspbrush_t *)context;
	if ( opaqueBrush == brush )
		return;
	if ( opaqueBrush->detail )
	{
		if ( !brush->detail || brush->portal )
			return;
	}
	for ( sideIndex = 0; sideIndex < brush->sideCount; sideIndex++ )
	{
		link = &brush->sides[sideIndex].visibleFragments;
		pl = &mapplanes[brush->sides[sideIndex].planenum];
		while ( *link )
			link = ClipWindingFragmentAgainstOpaqueBrush( link, pl->normal, opaqueBrush );
	}
}

static void ForEachOpaqueBrushInBounds_r( BrushSideTreeNode *node, const vec3_t mins, const vec3_t maxs, void *context, void (*callback)( bspbrush_t *brush, void *context ) )
{
	unsigned int brushIndex;

	if ( node->childCount )
	{
		for ( unsigned int childIndex = 0; childIndex < node->childCount; childIndex++ )
		{
			if ( BoundsOverlap( node->children[childIndex].mins, node->children[childIndex].maxs, mins, maxs ) )
				ForEachOpaqueBrushInBounds_r( &node->children[childIndex], mins, maxs, context, callback );
		}
	}
	else
	{
		for ( brushIndex = 0; brushIndex < node->brushCount; brushIndex++ )
		{
			if ( BoundsOverlap( node->brushes[brushIndex]->mins, node->brushes[brushIndex]->maxs, mins, maxs ) )
				callback( node->brushes[brushIndex], context );
		}
	}
}

static void ForEachOpaqueBrushInBounds( BrushSideTreeNode *node, const vec3_t mins, const vec3_t maxs, void *context, void (*callback)( bspbrush_t *brush, void *context ) )
{
	vec3_t expandedMins;
	vec3_t expandedMaxs;

	Vec3Set( expandedMins, mins[0] - ON_EPSILON, mins[1] - ON_EPSILON, mins[2] - ON_EPSILON );
	Vec3Set( expandedMaxs, maxs[0] + ON_EPSILON, maxs[1] + ON_EPSILON, maxs[2] + ON_EPSILON );
	ForEachOpaqueBrushInBounds_r( node, expandedMins, expandedMaxs, context, callback );
}

static void ClipBrushSides( bspbrush_t *brush )
{
	unsigned int sideIndex;
	winding_t *hull;
	HullWindingNode *fragment;
	vec3_t mins;
	vec3_t maxs;
	plane_t *plane;
	side_t *side;

	for ( sideIndex = 0; sideIndex < brush->sideCount; sideIndex++ )
	{
		if ( !brush->sides[sideIndex].winding )
			brush->sides[sideIndex].visibleHull = NULL;
		else
		{
			brush->sides[sideIndex].visibleFragments = AllocWindingListNode();
			brush->sides[sideIndex].visibleFragments->winding = CopyWinding( brush->sides[sideIndex].winding );
		}
	}
	ForEachOpaqueBrushInBounds( brushSideGlob.nodes, mins, maxs, brush, ClipBrushSidesAgainstOpaqueBrush );
	for ( sideIndex = 0; sideIndex < brush->sideCount; sideIndex++ )
	{
		side = &brush->sides[sideIndex];
		if ( !side->visibleFragments )
		{
			side->visibleHull = NULL;
			continue;
		}
		if ( !side->visibleFragments->next )
		{
			hull = side->visibleFragments->winding;
			FreeWindingListNode( side->visibleFragments );
			side->visibleHull = hull;
		}
		else
		{
			plane = &mapplanes[side->planenum];
			hull = BuildWindingListHull( plane->normal, side->visibleFragments );
			while ( side->visibleFragments )
			{
				fragment = side->visibleFragments;
				side->visibleFragments = fragment->next;
				FreeWinding( fragment->winding );
				FreeWindingListNode( fragment );
			}
			side->visibleHull = hull;
		}
	}
}

void CopyBrushSideWindings( const entity_t *entity )
{
	bspbrush_t *brush;
	unsigned int sideIndex;
	side_t *side;

	for ( brush = entity->brushes; brush; brush = brush->next )
	{
		for ( sideIndex = 0; sideIndex < brush->sideCount; sideIndex++ )
		{
			side = &brush->sides[sideIndex];
			if ( !side->winding )
				side->visibleHull = NULL;
			else
				side->visibleHull = CopyWinding( side->winding );
		}
	}
}

void ClipEntityBrushSides( const entity_t *entity )
{
	bspbrush_t *brush;

	assert( brushSideGlob.isTreeInitialized );
	if ( !brushSideGlob.hasOpaqueBrushes )
		CopyBrushSideWindings( entity );
	else
	{
		for ( brush = entity->brushes; brush; brush = brush->next )
			ClipBrushSides( brush );
	}
}

void CreateBrushSideDrawSurfs( const entity_t *entity )
{
	bspbrush_t *brush;
	unsigned int sideIndex;
	side_t *side;

	for ( brush = entity->brushes; brush; brush = brush->next )
	{
		for ( sideIndex = 0; sideIndex < brush->sideCount; sideIndex++ )
		{
			side = &brush->sides[sideIndex];
			if ( side->visibleHull )
				DrawSurfaceForSide( side, side->visibleHull, brush->mapInfoIndex, brush->entitynum, brush->brushnum, brush->cullgroup, brush->layerIndex );
		}
	}
}

HullWindingNode *ClipWindingToOpaqueBrushes( winding_t *w, const mapDrawSurface_t *skipSurface )
{
	WindingBrushClipWork work;
	vec3_t mins;
	vec3_t maxs;
	unsigned int idx;

	assert( brushSideGlob.isTreeInitialized );
	work.fragments = AllocWindingListNode();
	work.fragments->winding = w;
	if ( !brushSideGlob.hasOpaqueBrushes )
		return work.fragments;
	Vec3Copy( w->pts[0], mins );
	Vec3Copy( w->pts[0], maxs );
	for ( idx = 0; idx < w->ptCount; idx++ )
		AddPointToBounds( w->pts[idx], mins, maxs );
	WindingPlaneFromPoints( w, work.plane );
	work.skipSurface = skipSurface;
	ForEachOpaqueBrushInBounds( brushSideGlob.nodes, mins, maxs, &work, ClipWindingAgainstOpaqueBrush );
	return work.fragments;
}

winding_t *ClipWindingHullToOpaqueBrushes( winding_t *w, const mapDrawSurface_t *skipSurface, const vec3_t normal )
{
	HullWindingNode *fragments;
	HullWindingNode *fragment;

	fragments = ClipWindingToOpaqueBrushes( w, skipSurface );
	if ( !fragments )
		w = NULL;
	else if ( !fragments->next )
	{
		w = fragments->winding;
		FreeWindingListNode( fragments );
	}
	else
	{
		w = BuildWindingListHull( normal, fragments );
		while ( fragments )
		{
			fragment = fragments;
			fragments = fragments->next;
			FreeWinding( fragment->winding );
			FreeWindingListNode( fragment );
		}
	}
	return w;
}

bool WindingHasUnoccludedFragment( winding_t *w )
{
	HullWindingNode *fragments;
	HullWindingNode *fragment;

	fragments = ClipWindingToOpaqueBrushes( w, NULL );
	if ( !fragments )
		return false;
	while ( fragments )
	{
		fragment = fragments;
		fragments = fragments->next;
		FreeWinding( fragment->winding );
		FreeWindingListNode( fragment );
	}
	return true;
}
