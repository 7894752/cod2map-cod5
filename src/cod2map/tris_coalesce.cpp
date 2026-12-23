/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#define COD2MAP_TRIS_COALESCE_CPP
#include "qbsp.h"
#include "tris.h"
#include "materials.h"

// Merge overlapping coplanar triangle surfaces within a visibility group.
// Surfaces are indexed in an axial BSP tree; intersecting pairs are split
// into the outside pieces and a shared piece with coalesced properties.

#define MAX_COINCIDENT_WINDINGS 8
#define COINCIDENT_EPSILON 0.05f
#define COINCIDENT_FIXED_EPSILON 819
#define COALESCE_HASH_SIZE 256
#define COALESCE_LEAF_SURFS 16

struct WindingSurfList
{
	WindingSurfList *next;
	triSurf_t *surf;
};

struct WindingSurfBspNode
{
	int axis; // -1 for a leaf
	union
	{
		fixed_t dist;
		WindingSurfList *surfs;
	};
	WindingSurfBspNode *children[2];
};

struct CoalesceSplit
{
	int axis;
	int backCount;
	int frontCount;
	int crossCount;
};

struct CoalesceGlobals
{
	triSurfProps_t *propsHash[COALESCE_HASH_SIZE];
	WindingSurfBspNode *tree;
	triSurf_t **listHead;
	unsigned short checkCount;
};

static CoalesceGlobals coalesceGlob;

triSurfProps_t *CopyTriSurfProps( const triSurfProps_t *props );
void SetTrisTransientMode( int mode, qboolean keepTransients );
bool Material_HasLayeredTechniqueSet( const MaterialRaw *material );
void PrintWindingMapError( int type, winding_t *w, int mapIndex, int entitynum, int brushnum, const char *fmt, ... );

static WindingSurfBspNode *BuildCoalesceTree_r( WindingSurfList *surfs, int surfCount );

inline fixed_t FixedMidpoint( fixed_t a, fixed_t b )
{
	__int64 sum;
	sum = a + b;
	return (fixed_t)(sum >> 1);
}

inline void FixedVec3Midpoint( const fixedvec3_t a, const fixedvec3_t b, fixedvec3_t out )
{
	out[0] = FixedMidpoint( a[0], b[0] );
	out[1] = FixedMidpoint( a[1], b[1] );
	out[2] = FixedMidpoint( a[2], b[2] );
}

static int CoalesceBoundsSide( fixed_t mins, fixed_t maxs, fixed_t dist )
{
	if ( mins > dist + COINCIDENT_FIXED_EPSILON ) return SIDE_FRONT;
	if ( maxs < dist - COINCIDENT_FIXED_EPSILON ) return SIDE_BACK;
	return SIDE_CROSS;
}

static int ForEachCoalesceLeaf( WindingSurfBspNode *node, const FixedBounds bounds, int (*callback)( WindingSurfBspNode *leaf, triSurf_t *surf ), triSurf_t *surf )
{
	int side;
	int result;
	while ( node->axis != -1 )
	{
		side = CoalesceBoundsSide( bounds[0][node->axis], bounds[1][node->axis], node->dist );
		if ( side != SIDE_CROSS ) node = node->children[side];
		else
		{
			result = ForEachCoalesceLeaf( node->children[SIDE_BACK], bounds, callback, surf );
			if ( result == 1 ) return result;
			node = node->children[SIDE_FRONT];
		}
	}
	return callback( node, surf );
}

static int RemoveSurfFromCoalesceLeaf( WindingSurfBspNode *leaf, triSurf_t *surf )
{
	WindingSurfList **prev;
	WindingSurfList *removed;
	for ( prev = &leaf->surfs; *prev; )
	{
		if ( (*prev)->surf == surf )
		{
			removed = *prev;
			*prev = (*prev)->next;
			delete removed;
		}
		else prev = &(*prev)->next;
	}
	return 0;
}

static int AddSurfToCoalesceLeaf( WindingSurfBspNode *leaf, triSurf_t *surf )
{
	WindingSurfList *link;
	WindingSurfList **tail;
	link = new WindingSurfList;
	link->surf = surf;
	link->next = NULL;
	tail = &leaf->surfs;
	while ( *tail )
		tail = &(*tail)->next;
	*tail = link;
	return 0;
}

static bool CoalescePropsHaveHigherPriority( const triSurfProps_t *a, const triSurfProps_t *b )
{
	return MaterialHasHigherPriority( a->ds->mtlTex, b->ds->mtlTex );
}

static int CollectCoalesceProps( triSurfProps_t *props, triSurfProps_t **propsArray, int propsCount, const FixedWinding *fw )
{
	triPropsLink_t *link;
	int propsIndex;
	fixedvec3_t center;
	vec3_t centerFloat;
	if ( props->coalesceChain )
	{
		for ( link = props->coalesceChain; link; link = link->next ) propsCount = CollectCoalesceProps( link->props, propsArray, propsCount, fw );
		return propsCount;
	}
	for ( propsIndex = 0; propsIndex < propsCount; propsIndex++ )
	{
		if ( TriSurfPropsMatch( propsArray[propsIndex], props, fw ) ) return propsCount;
	}
	if ( propsCount == MAX_COINCIDENT_WINDINGS )
	{
		FixedWindingCenter( fw, center );
		FixedVec3ToFloat( center, centerFloat );
		Error( "MAX_COINCIDENT_WINDINGS (%i) exceeded.  Too many polys overlap at %g %g %g.\n", MAX_COINCIDENT_WINDINGS, centerFloat[0], centerFloat[1], centerFloat[2] );
	}
	sanityCheck( propsIndex == propsCount );
	while ( propsIndex > 0 && CoalescePropsHaveHigherPriority( props, propsArray[propsIndex - 1] ) )
	{
		propsArray[propsIndex] = propsArray[propsIndex - 1];
		propsIndex--;
	}
	propsArray[propsIndex] = props;
	return propsCount + 1;
}

static int CoalesceChainMatchesArray( const triPropsLink_t *coalesceChain, triSurfProps_t **coalesceArray, int coalesceCount )
{
	int index;
	assert( coalesceChain );
	assert( coalesceArray );
	assert( coalesceCount >= 2 );
	for ( index = 0; index < coalesceCount; index++, coalesceChain = coalesceChain->next )
	{
		if ( !coalesceChain || coalesceArray[index] != coalesceChain->props ) return 0;
	}
	if ( coalesceChain )
		return 0;
	return 1;
}

static triPropsLink_t *BuildCoalesceChain( triSurfProps_t **coalesceArray, int coalesceCount )
{
	triPropsLink_t *link;
	if ( !coalesceCount ) return NULL;
	link = new triPropsLink_t;
	link->props = coalesceArray[0];
	link->props->ds->isCoalesced = true;
	link->next = BuildCoalesceChain( coalesceArray + 1, coalesceCount - 1 );
	return link;
}

triPropsLink_t *CopyTriPropsLinkChain( const triPropsLink_t *chain )
{
	triPropsLink_t *copy;
	if ( !chain ) return NULL;
	copy = new triPropsLink_t;
	if ( !copy ) Error( "Out of memory" );
	copy->props = CopyTriSurfProps( chain->props );
	copy->next = CopyTriPropsLinkChain( chain->next );
	return copy;
}

static int HashCoalesceArray( triSurfProps_t **coalesceArray, int coalesceCount )
{
	const byte *c;
	unsigned int byteIndex;
	int hash;
	hash = 0;
	c = (const byte *)coalesceArray;
	for ( byteIndex = 0; byteIndex < coalesceCount * sizeof( *coalesceArray ); byteIndex++ )
		hash += (byteIndex + 117) * hash + c[byteIndex];
	return hash & (COALESCE_HASH_SIZE - 1);
}

static int CountHiddenCoalesceProps( triSurfProps_t **coalesceArray, int coalesceCount )
{
	int hiddenCount;
	int index;
	hiddenCount = 0;
	for ( index = 1; index < coalesceCount; index++ )
	{
		if ( (coalesceArray[index]->ds->mtlTex->info.toolFlags & 0x70) == 0x10 ) hiddenCount = index;
	}
	return hiddenCount;
}

static void GetCoalescedLightmapVectors( triSurfProps_t **coalesceArray, int coalesceCount, vec4_t lmapVecs[2] )
{
	int index;
	for ( index = 0; index < coalesceCount; index++ )
	{
		if ( coalesceArray[index]->ds->mtlTex->info.gameFlags & 2 )
		{
			memcpy( lmapVecs, coalesceArray[index]->lmapVecs, sizeof( coalesceArray[index]->lmapVecs ) );
			return;
		}
	}
	sanityCheck( Vec4Compare( lmapVecs[0], vec4_origin ) );
	sanityCheck( Vec4Compare( lmapVecs[1], vec4_origin ) );
}

static triSurfProps_t *CoalesceSurfProps( triSurfProps_t *props0, triSurfProps_t *props1, const FixedWinding *fw )
{
	triSurfProps_t *coalesceArray[MAX_COINCIDENT_WINDINGS];
	int coalesceCount;
	int hiddenCount;
	int hash;
	triSurfProps_t *coalescedSurfProps;
	if ( TriSurfPropsMatch( props0, props1, fw ) ) return props0;
	coalesceCount = 0;
	coalesceCount = CollectCoalesceProps( props0, coalesceArray, coalesceCount, fw );
	coalesceCount = CollectCoalesceProps( props1, coalesceArray, coalesceCount, fw );
	if ( coalesceCount == 1 ) return coalesceArray[0];
	assert( coalesceCount >= 2 );
	hiddenCount = CountHiddenCoalesceProps( coalesceArray, coalesceCount );
	bcassert( hiddenCount, coalesceCount );
	if ( hiddenCount == coalesceCount - 1 )
	{
		assert( coalesceArray[coalesceCount - 1] );
		assert( coalesceArray[coalesceCount - 1]->coalesceChain == NULL );
		assert( coalesceArray[coalesceCount - 1]->ds->mtlTex != NULL );
		return coalesceArray[coalesceCount - 1];
	}
	hash = HashCoalesceArray( coalesceArray + hiddenCount, coalesceCount - hiddenCount );
	for ( coalescedSurfProps = coalesceGlob.propsHash[hash]; coalescedSurfProps; coalescedSurfProps = coalescedSurfProps->next )
	{
		assert( coalescedSurfProps->coalesceChain );
		if ( CoalesceChainMatchesArray( coalescedSurfProps->coalesceChain, coalesceArray + hiddenCount, coalesceCount - hiddenCount ) ) return coalescedSurfProps;
	}
	coalescedSurfProps = new triSurfProps_t;
	memset( coalescedSurfProps, 0, sizeof( *coalescedSurfProps ) );
	Vec4Copy( props0->plane, coalescedSurfProps->plane );
	GetCoalescedLightmapVectors( coalesceArray + hiddenCount, coalesceCount - hiddenCount, coalescedSurfProps->lmapVecs );
	coalescedSurfProps->ds = coalesceArray[hiddenCount]->ds;
	coalescedSurfProps->lmapIndex = LIGHTMAP_NONE;
	coalescedSurfProps->twoSided = (props0->twoSided || props1->twoSided) ? qtrue : qfalse;
	coalescedSurfProps->noDraw = (props0->noDraw && props1->noDraw) ? qtrue : qfalse;
	if ( props0->gridSize == 0 || props1->gridSize == 0 ) coalescedSurfProps->gridSize = props0->gridSize + props1->gridSize;
	else coalescedSurfProps->gridSize = I_fmin( props0->gridSize, props1->gridSize );
	coalescedSurfProps->coalesceChain = BuildCoalesceChain( coalesceArray + hiddenCount, coalesceCount - hiddenCount );
	coalescedSurfProps->next = coalesceGlob.propsHash[hash];
	coalesceGlob.propsHash[hash] = coalescedSurfProps;
	return coalescedSurfProps;
}

static void InitCoalesceLeaf( WindingSurfBspNode *bspNode, WindingSurfList *surfs )
{
	assert( bspNode );
	bspNode->axis = -1;
	bspNode->surfs = surfs;
}

static void CoalesceListBounds( WindingSurfList *surfs, int surfCount, FixedBounds bounds )
{
	WindingSurfList *iter;
	ClearFixedBounds( bounds );
	for ( iter = surfs; iter; iter = iter->next ) AddFixedBounds( iter->surf->fixedBounds, bounds );
}

static void RecomputeCoalesceSplitBounds( WindingSurfList *surfs, int surfCount, FixedBounds bounds, const fixedvec3_t splitPlanes, int axisCounts[3] )
{
	int axis;
	WindingSurfList *iter;
	ClearFixedBounds( bounds );
	for ( axis = 0; axis < 3; axis++ )
	{
		axisCounts[axis] = 0;
		for ( iter = surfs; iter; iter = iter->next )
		{
			if ( CoalesceBoundsSide( iter->surf->fixedBounds[0][axis], iter->surf->fixedBounds[1][axis], splitPlanes[axis] ) == SIDE_CROSS ) continue;
			axisCounts[axis]++;
			if ( bounds[0][axis] > iter->surf->fixedBounds[0][axis] ) bounds[0][axis] = iter->surf->fixedBounds[0][axis];
			if ( bounds[1][axis] < iter->surf->fixedBounds[1][axis] ) bounds[1][axis] = iter->surf->fixedBounds[1][axis];
		}
	}
}

static bool EvaluateCoalesceSplit( fixed_t dist, WindingSurfList *surfs, int surfCount, CoalesceSplit *split )
{
	int axis;
	WindingSurfList *iter;
	int side;
	axis = split->axis;
	split->backCount = 0;
	split->frontCount = 0;
	split->crossCount = 0;
	for ( iter = surfs; iter; iter = iter->next )
	{
		side = CoalesceBoundsSide( iter->surf->fixedBounds[0][axis], iter->surf->fixedBounds[1][axis], dist );
		sanityCheckWithInt( side == SIDE_FRONT || side == SIDE_BACK || side == SIDE_CROSS, side );
		if ( side == SIDE_FRONT ) split->frontCount++;
		if ( side == SIDE_BACK ) split->backCount++;
		if ( side == SIDE_CROSS ) split->crossCount++;
	}
	if ( split->backCount + split->crossCount == surfCount || split->frontCount + split->crossCount == surfCount ) return false;
	else return true;
}

static void SplitCoalesceNode( WindingSurfBspNode *bspNode, fixed_t dist, int axis, WindingSurfList *surfs )
{
	WindingSurfList *frontList;
	WindingSurfList *backList;
	int frontCount;
	int backCount;
	WindingSurfList *link;
	WindingSurfList *nextEntry;
	WindingSurfList *copy;
	int side;
	frontList = NULL;
	backList = NULL;
	frontCount = 0;
	backCount = 0;
	for ( link = surfs; link; link = nextEntry )
	{
		nextEntry = link->next;
		side = CoalesceBoundsSide( link->surf->fixedBounds[0][axis], link->surf->fixedBounds[1][axis], dist );
		if ( side == SIDE_BACK )
		{
			link->next = backList;
			backList = link;
			backCount++;
		}
		else
		{
			sanityCheckWithInt( side == SIDE_FRONT || side == SIDE_CROSS, side );
			if ( side == SIDE_CROSS )
			{
				copy = new WindingSurfList;
				if ( !copy ) Error( "out of memory: WindingSurfList" );
				copy->surf = link->surf;
				copy->next = backList;
				backList = copy;
				backCount++;
			}
			link->next = frontList;
			frontList = link;
			frontCount++;
		}
	}
	bspNode->axis = axis;
	bspNode->dist = dist;
	bspNode->children[SIDE_BACK] = BuildCoalesceTree_r( backList, backCount );
	bspNode->children[SIDE_FRONT] = BuildCoalesceTree_r( frontList, frontCount );
}

static int CoalesceSplitCost( const CoalesceSplit *split )
{
	return abs( split->backCount - split->frontCount ) + split->crossCount;
}

static bool CoalesceSplitIsBetter( const CoalesceSplit *candidate, const CoalesceSplit *best )
{
	return CoalesceSplitCost( candidate ) < CoalesceSplitCost( best );
}

static bool ChooseCoalesceSplit( CoalesceSplit *best, WindingSurfList *surfs, int surfCount, const fixedvec3_t splitPlanes )
{
	CoalesceSplit candidate;
	best->axis = -1;
	for ( candidate.axis = 0; candidate.axis < 3; candidate.axis++ )
	{
		if ( EvaluateCoalesceSplit( splitPlanes[candidate.axis], surfs, surfCount, &candidate ) )
		{
			if ( best->axis == -1 || CoalesceSplitIsBetter( &candidate, best ) ) *best = candidate;
		}
	}
	return best->axis != -1;
}

static WindingSurfBspNode *BuildCoalesceTree_r( WindingSurfList *surfs, int surfCount )
{
	WindingSurfBspNode *top;
	FixedBounds bounds;
	fixedvec3_t midpoint;
	CoalesceSplit split;
	int axisCounts[3];
	int pass;
	top = new WindingSurfBspNode;
	if ( !top ) Error( "out of memory: WindingSurfBspNode" );
	if ( surfCount <= COALESCE_LEAF_SURFS )
	{
		InitCoalesceLeaf( top, surfs );
		return top;
	}
	CoalesceListBounds( surfs, surfCount, bounds );
	FixedVec3Midpoint( bounds[0], bounds[1], midpoint );
	if ( ChooseCoalesceSplit( &split, surfs, surfCount, midpoint ) )
	{
		SplitCoalesceNode( top, midpoint[split.axis], split.axis, surfs );
		return top;
	}
	else
	{
		for ( pass = 0; pass < 10; pass++ )
		{
			RecomputeCoalesceSplitBounds( surfs, surfCount, bounds, midpoint, axisCounts );
			FixedVec3Midpoint( bounds[0], bounds[1], midpoint );
			if ( ChooseCoalesceSplit( &split, surfs, surfCount, midpoint ) )
			{
				SplitCoalesceNode( top, midpoint[split.axis], split.axis, surfs );
				return top;
			}
			else if ( surfCount < 256 )
			{
				InitCoalesceLeaf( top, surfs );
				return top;
			}
		}
		qprintf( "Failed to find a valid split plane for leaf with %d triangles.\n", surfCount );
		InitCoalesceLeaf( top, surfs );
		return top;
	}
}

static void BuildCoalesceTree( triSurf_t **listHead, FixedBounds bounds )
{
	int surfCount;
	WindingSurfList *surfs;
	triSurf_t *surf;
	WindingSurfList *link;
	surfCount = 0;
	surfs = NULL;
	for ( surf = *listHead; surf; surf = surf->visGroupNext )
	{
		if ( surf->props->ds->mtlTex->info.surfaceFlags & SURF_NODRAW ) continue;
		surf->fw = WindingToFixed( surf->w );
		FixedWindingBounds( surf->fw, surf->fixedBounds );
		surfCount++;
		link = new WindingSurfList;
		link->surf = surf;
		link->next = surfs;
		surfs = link;
	}
	CoalesceListBounds( surfs, surfCount, bounds );
	coalesceGlob.tree = BuildCoalesceTree_r( surfs, surfCount );
	coalesceGlob.listHead = listHead;
	coalesceGlob.checkCount = 0;
}

static void FreeCoalesceTree_r( WindingSurfBspNode *node )
{
	WindingSurfList *link;
	assert( node );
	if ( node->axis == -1 )
	{
		while ( node->surfs )
		{
			FreeFixedWinding( node->surfs->surf->fw );
			node->surfs->surf->fw = NULL;
			link = node->surfs;
			node->surfs = node->surfs->next;
			delete link;
		}
	}
	else
	{
		FreeCoalesceTree_r( node->children[0] );
		FreeCoalesceTree_r( node->children[1] );
	}
	delete node;
}

static void FreeCoalesceTree()
{
	FreeCoalesceTree_r( coalesceGlob.tree );
	coalesceGlob.tree = NULL;
	coalesceGlob.listHead = NULL;
}

static int CanMergeCoalesceSurfs( const triSurf_t *surf0, const triSurf_t *surf1 )
{
	double dist[2];
	const float *plane;
	int mergeOrder;
	if ( Vec3Dot( surf0->props->plane, surf1->props->plane ) < 0.99f )
		return 0;
	if ( !FixedBoundsOverlap( surf0->fixedBounds, surf1->fixedBounds, COINCIDENT_FIXED_EPSILON ) )
		return 0;
	dist[0] = FixedWindingMaxPlaneDistance( surf1->fw, surf0->props->plane, surf0->props->plane[3] );
	dist[1] = FixedWindingMaxPlaneDistance( surf0->fw, surf1->props->plane, surf1->props->plane[3] );
	if ( dist[0] <= dist[1] )
	{
		if ( dist[0] > COINCIDENT_EPSILON ) return 0;
		plane = surf0->props->plane;
		mergeOrder = 1;
	}
	else
	{
		if ( dist[1] > COINCIDENT_EPSILON ) return 0;
		plane = surf1->props->plane;
		mergeOrder = 2;
	}
	if ( surf0->props->twoSided || surf1->props->twoSided )
	{
		if ( FixedWindingsDisjoint( surf0->fw, surf1->fw, plane, COINCIDENT_EPSILON ) ) return 0;
	}
	else
	{
		if ( !FixedWindingsAreEqual( surf0->fw, surf1->fw, plane, COINCIDENT_EPSILON ) ) return 0;
	}
	return mergeOrder;
}

static void AddCoalesceSurf( FixedWinding *fw, triSurfProps_t *props, triSurf_t *prev )
{
	triSurf_t *surf;
	if ( FixedWindingIsReversed( fw, props->plane ) )
	{
		FreeFixedWinding( fw );
		return;
	}
	surf = InsertTriSurfAfter( fw, props, prev );
	FixedWindingBounds( surf->fw, surf->fixedBounds );
	ForEachCoalesceLeaf( coalesceGlob.tree, surf->fixedBounds, AddSurfToCoalesceLeaf, surf );
}

static FixedWinding *ChopCoalesceSurf( triSurf_t *surf, const FixedWinding *chop, const vec3_t planeNormal, bool debug )
{
	FixedWinding *remain;
	FixedWinding *front;
	FixedWinding *back;
	vec3_t edgeNormal;
	double dist;
	bool anyFrontYet;
	unsigned int m;
	int prev;
	assert( surf );
	assert( chop );
	assert( planeNormal );
	remain = surf->fw;
	surf->fw = NULL;
	anyFrontYet = false;
	for ( prev = chop->ptCount - 1, m = 0; m < chop->ptCount && remain; prev = m, m++ )
	{
		if ( !FixedEdgePlane( chop->p[prev], chop->p[m], planeNormal, edgeNormal, &dist ) )
		{
			FreeFixedWinding( remain );
			return NULL;
		}
		ClipFixedWinding( remain, chop, edgeNormal, dist, COINCIDENT_EPSILON, &front, &back );
		assert( back || anyFrontYet );
		if ( front )
		{
			AddCoalesceSurf( front, surf->props, surf );
			anyFrontYet = true;
		}
		FreeFixedWinding( remain );
		remain = back;
	}
	return remain;
}

static void MergeCoalesceSurfs( triSurf_t *surf0, triSurf_t *surf1, bool debug )
{
	FixedWinding *copy0;
	FixedWinding *fw;
	triSurfProps_t *p;
	assert( surf0 );
	assert( surf1 );
	sanityCheck( surf0->fw );
	sanityCheck( surf1->fw );
	sanityCheck( surf0->fw != surf1->fw );
	sanityCheck( surf0->props );
	sanityCheck( surf1->props );
	ForEachCoalesceLeaf( coalesceGlob.tree, surf0->fixedBounds, RemoveSurfFromCoalesceLeaf, surf0 );
	ForEachCoalesceLeaf( coalesceGlob.tree, surf1->fixedBounds, RemoveSurfFromCoalesceLeaf, surf1 );
	copy0 = CopyFixedWinding( surf0->fw );
	fw = ChopCoalesceSurf( surf0, surf1->fw, surf0->props->plane, debug );
	if ( fw ) FreeFixedWinding( fw );
	fw = ChopCoalesceSurf( surf1, copy0, surf0->props->plane, debug );
	if ( fw )
	{
		p = CoalesceSurfProps( surf0->props, surf1->props, fw );
		AddCoalesceSurf( fw, p, surf0 );
	}
	FreeFixedWinding( copy0 );
	surf0->fw = NULL;
	surf1->fw = NULL;
	UnlinkTriSurf( surf0, coalesceGlob.listHead );
	UnlinkTriSurf( surf1, coalesceGlob.listHead );
	FreeTriSurf( surf0 );
	FreeTriSurf( surf1 );
}

static int MergeCoalesceSurfsInLeaf( WindingSurfBspNode *leaf, triSurf_t *surf )
{
	WindingSurfList *iter;
	bool debug;
	assert( surf->transient.coalesce.checkCount == coalesceGlob.checkCount );
	assert( surf->transient.coalesce.alreadyVisited );
	for ( iter = leaf->surfs; iter->surf != surf; iter = iter->next )
	{
		if ( iter->surf->transient.coalesce.checkCount == coalesceGlob.checkCount ) continue;
		assert( iter->surf != surf );
		iter->surf->transient.coalesce.checkCount = coalesceGlob.checkCount;
		int mergeOrder = CanMergeCoalesceSurfs( surf, iter->surf );
		if ( !mergeOrder ) continue;
		// debug watch pointers
		debug = surf == (triSurf_t *)0x512D0700 && iter->surf == (triSurf_t *)0x5383FFA8;
		if ( mergeOrder == 1 ) MergeCoalesceSurfs( surf, iter->surf, debug );
		else MergeCoalesceSurfs( iter->surf, surf, debug );
		return 1;
	}
	return 0;
}

static void ValidateVisGroupList( triSurf_t **listHead )
{
	triSurf_t *surf;
	assert( listHead );
	surf = *listHead;
	if ( surf )
	{
		assert( surf->visGroupPrev == NULL );
		while ( surf->visGroupNext )
		{
			assert( surf->visGroupNext->visGroupPrev == surf );
			surf = surf->visGroupNext;
		}
	}
}

void ConvertTriSurfToLayered( triSurf_t *surf )
{
	mapDrawSurface_t *ds;
	if ( !Material_HasLayeredTechniqueSet( surf->props->ds->mtlTex ) ) return;
	ds = surf->props->ds;
	PrintWindingMapError( 0, surf->w, ds->mapName, ds->entitynum, ds->brushnum,
		"surface '%s' is partially floating or needs to be aligned", Material_GetName( surf->props->ds->mtlTex ) );
}

static void CheckCoalescedLayeredSurfs( triSurf_t *list )
{
	triSurf_t *surf;
	for ( surf = list; surf; surf = surf->visGroupNext )
	{
		if ( !surf->props->coalesceChain ) continue;
		if ( (surf->props->coalesceChain->props->ds->mtlTex->info.toolFlags & 0x70) == 0x70 )
		{
			ConvertTriSurfToLayered( surf );
			continue;
		}
	}
}

static void MergeCoalesceTree_r( WindingSurfBspNode *node, FixedBounds bounds )
{
	fixed_t savedMax;
	WindingSurfList *iter;
	triSurf_t *surf;
	int res;
	while ( node->axis != -1 )
	{
		savedMax = bounds[1][node->axis];
		bounds[1][node->axis] = node->dist;
		MergeCoalesceTree_r( node->children[SIDE_BACK], bounds );
		bounds[1][node->axis] = savedMax;
		bounds[0][node->axis] = node->dist;
		node = node->children[SIDE_FRONT];
	}
	iter = node->surfs;
	while ( iter )
	{
		surf = iter->surf;
		if ( surf->transient.coalesce.alreadyVisited )
		{
			iter = iter->next;
			continue;
		}
		coalesceGlob.checkCount++;
		surf->transient.coalesce.alreadyVisited = true;
		surf->transient.coalesce.checkCount = coalesceGlob.checkCount;
		if ( FixedBoundsContain( surf->fixedBounds, bounds, COINCIDENT_FIXED_EPSILON ) ) res = MergeCoalesceSurfsInLeaf( node, surf );
		else res = ForEachCoalesceLeaf( coalesceGlob.tree, surf->fixedBounds, MergeCoalesceSurfsInLeaf, surf );
		iter = res == 1 ? node->surfs : iter->next;
	}
}

void CoalesceTriSurfs( triSurf_t **listHead )
{
	FixedBounds bounds;
	ValidateVisGroupList( listHead );
	BuildCoalesceTree( listHead, bounds );
	SetTrisTransientMode( TRIS_TRANSIENT_COALESCE, qfalse );
	MergeCoalesceTree_r( coalesceGlob.tree, bounds );
	SetTrisTransientMode( TRIS_TRANSIENT_NONE, qtrue );
	CheckCoalescedLayeredSurfs( *listHead );
	FreeCoalesceTree();
}

void ClearCoalescedSurfPropsHash()
{
	memset( coalesceGlob.propsHash, 0, sizeof( coalesceGlob.propsHash ) );
}
