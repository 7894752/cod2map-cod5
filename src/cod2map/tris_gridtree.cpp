/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "qbsp.h"
#include "tris.h"

// Fixed-depth spatial tree storing triangle surfaces at the smallest node
// containing their bounds.

#define WINDING_TREE_LEAF_DEPTH 20u
float RadiusFromBounds( const vec3_t mins, const vec3_t maxs );

#define WINDING_TREE_NODE_COUNT ((2 << WINDING_TREE_LEAF_DEPTH) - 1)

struct GridTreeNode
{
	float dist[2];
	triSurf_t *list;
};

// The nodes form an implicit complete binary tree stored in one array: node 0 is the root and
// node n has its front child at 2n + 1 and its back child at 2n + 2, so a leaf index follows
// from the path of sides alone and no child pointers are stored.

struct GridTreeGlobals
{
	GridTreeNode *root;
	vec3_t mins;
	vec3_t maxs;
	bool rootOnly;
};

static const int gridTreeAxis[WINDING_TREE_LEAF_DEPTH + 1] = { 0, 1, 0, 1, 0, 1, 2, 0, 1, 0, 1, 0, 1, 2, 0, 1, 0, 1, 0, 1, 2 };
static GridTreeGlobals gridTreeGlob;

static inline int GridTreeChild( int nodeIndex, int side )
{
	assert( side == SIDE_FRONT || side == SIDE_BACK );
	return nodeIndex * 2 + 1 + side;
}

static void BuildGridTree_r( int nodeIndex, const vec3_t mins, const vec3_t maxs, int depth )
{
	int axis;
	GridTreeNode *treeNode;
	vec3_t backMaxs;
	vec3_t frontMins;
	axis = gridTreeAxis[depth];
	treeNode = &gridTreeGlob.root[nodeIndex];
	treeNode->dist[SIDE_FRONT] = (maxs[axis] + mins[axis]) * 0.5;
	treeNode->dist[SIDE_BACK] = treeNode->dist[SIDE_FRONT];
	treeNode->list = NULL;
	if ( depth == WINDING_TREE_LEAF_DEPTH ) return;
	Vec3Copy( maxs, backMaxs );
	backMaxs[axis] = treeNode->dist[SIDE_FRONT];
	Vec3Copy( mins, frontMins );
	frontMins[axis] = treeNode->dist[SIDE_BACK];
	BuildGridTree_r( GridTreeChild( nodeIndex, SIDE_BACK ), mins, backMaxs, depth + 1 );
	BuildGridTree_r( GridTreeChild( nodeIndex, SIDE_FRONT ), frontMins, maxs, depth + 1 );
}

void BuildGridTree( const vec3_t mins, const vec3_t maxs )
{
	assert( gridTreeGlob.root );
	Vec3Copy( mins, gridTreeGlob.mins );
	Vec3Copy( maxs, gridTreeGlob.maxs );
	if ( RadiusFromBounds( mins, maxs ) < 100.0 )
	{
		GridTreeNode *root = gridTreeGlob.root;
		gridTreeGlob.rootOnly = true;
		root->dist[SIDE_FRONT] = 0;
		root->dist[SIDE_BACK] = 0;
		root->list = NULL;
	}
	else
	{
		gridTreeGlob.rootOnly = false;
		BuildGridTree_r( 0, mins, maxs, 0 );
	}
}

static int GridTreeBoundsSide( const vec3_t mins, const vec3_t maxs, int nodeIndex, int depth )
{
	int axis;
	GridTreeNode *node;
	assert( depth >= 0 && depth < WINDING_TREE_LEAF_DEPTH );
	axis = gridTreeAxis[depth];
	node = &gridTreeGlob.root[nodeIndex];
	if ( maxs[axis] <= node->dist[SIDE_BACK] ) return SIDE_BACK;
	if ( mins[axis] >= node->dist[SIDE_FRONT] ) return SIDE_FRONT;
	return SIDE_CROSS;
}

static GridTreeNode *FindGridTreeNode( const vec3_t mins, const vec3_t maxs )
{
	int nodeIndex;
	int side;
	unsigned int depth;
	assert( mins );
	assert( maxs );
	assert( gridTreeGlob.root );
	if ( gridTreeGlob.rootOnly )
		return gridTreeGlob.root;
	nodeIndex = 0;
	for ( depth = 0; depth < WINDING_TREE_LEAF_DEPTH; depth++ )
	{
		side = GridTreeBoundsSide( mins, maxs, nodeIndex, depth );
		if ( side == SIDE_CROSS ) break;
		nodeIndex = GridTreeChild( nodeIndex, side );
	}
	return &gridTreeGlob.root[nodeIndex];
}

static void LinkGridTreeEntry( GridTreeNode *node, triSurf_t *entry )
{
	assert( node );
	entry->gridTreePrev = NULL;
	entry->gridTreeNext = node->list;
	if ( entry->gridTreeNext ) entry->gridTreeNext->gridTreePrev = entry;
	node->list = entry;
}

void LinkTriSurfIntoGridTree( triSurf_t *surf )
{
	GridTreeNode *node;
	node = FindGridTreeNode( surf->mins, surf->maxs );
	LinkGridTreeEntry( node, surf );
}

static void UnlinkGridTreeEntry( GridTreeNode *node, triSurf_t *entry )
{
	assert( node );
	if ( entry->gridTreeNext ) entry->gridTreeNext->gridTreePrev = entry->gridTreePrev;
	if ( entry->gridTreePrev )
	{
		assert( node->list != entry );
		entry->gridTreePrev->gridTreeNext = entry->gridTreeNext;
	}
	else
	{
		assert( node->list == entry );
		node->list = entry->gridTreeNext;
		assert( node->list == NULL || node->list->gridTreePrev == NULL );
	}
	entry->gridTreePrev = NULL;
	entry->gridTreeNext = NULL;
}

void UnlinkTriSurfFromGridTree( triSurf_t *surf )
{
	GridTreeNode *node;
	if ( !gridTreeGlob.root ) return;
	if ( surf->gridTreeNext ) surf->gridTreeNext->gridTreePrev = surf->gridTreePrev;
	if ( surf->gridTreePrev ) surf->gridTreePrev->gridTreeNext = surf->gridTreeNext;
	else
	{
		node = FindGridTreeNode( surf->mins, surf->maxs );
		assert( node );
		if ( node->list == surf )
		{
			node->list = surf->gridTreeNext;
			assert( node->list == NULL || node->list->gridTreePrev == NULL );
		}
	}
	surf->gridTreePrev = NULL;
	surf->gridTreeNext = NULL;
}

static void BuildGridTreeSurfaceLists_r( int nodeIndex, const vec3_t mins, const vec3_t maxs, int depth )
{
	GridTreeNode *splitNode;
	GridTreeNode *backNode;
	GridTreeNode *frontNode;
	int axis;
	float middle;
	float marginLimit;
	triSurf_t *surf;
	triSurf_t *next;
	float lowDelta;
	float aboveDelta;
	vec3_t backMaxs;
	vec3_t frontMins;
	splitNode = &gridTreeGlob.root[nodeIndex];
	if ( !splitNode->list ) return;
	backNode = &gridTreeGlob.root[GridTreeChild( nodeIndex, SIDE_BACK )];
	frontNode = &gridTreeGlob.root[GridTreeChild( nodeIndex, SIDE_FRONT )];
	axis = gridTreeAxis[depth];
	middle = (maxs[axis] + mins[axis]) * 0.5;
	marginLimit = (maxs[axis] - mins[axis]) * (depth * (0.15f / (WINDING_TREE_LEAF_DEPTH - 1)) + 0.1f);
	splitNode->dist[SIDE_BACK] = middle;
	splitNode->dist[SIDE_FRONT] = middle;
	for ( surf = splitNode->list; surf; surf = next )
	{
		next = surf->gridTreeNext;
		lowDelta = surf->mins[axis] - middle;
		aboveDelta = surf->maxs[axis] - middle;
		if ( aboveDelta > -lowDelta )
		{
			if ( -lowDelta < marginLimit )
			{
				UnlinkGridTreeEntry( splitNode, surf );
				LinkGridTreeEntry( frontNode, surf );
				if ( splitNode->dist[SIDE_BACK] > surf->mins[axis] ) splitNode->dist[SIDE_BACK] = surf->mins[axis];
			}
		}
		else
		{
			if ( aboveDelta < marginLimit )
			{
				UnlinkGridTreeEntry( splitNode, surf );
				LinkGridTreeEntry( backNode, surf );
				if ( splitNode->dist[SIDE_FRONT] < surf->maxs[axis] ) splitNode->dist[SIDE_FRONT] = surf->maxs[axis];
			}
		}
	}
	Vec3Copy( maxs, backMaxs );
	backMaxs[axis] = splitNode->dist[SIDE_FRONT];
	Vec3Copy( mins, frontMins );
	frontMins[axis] = splitNode->dist[SIDE_BACK];
	if ( depth + 1 != WINDING_TREE_LEAF_DEPTH )
	{
		BuildGridTreeSurfaceLists_r( GridTreeChild( nodeIndex, SIDE_BACK ), mins, backMaxs, depth + 1 );
		BuildGridTreeSurfaceLists_r( GridTreeChild( nodeIndex, SIDE_FRONT ), frontMins, maxs, depth + 1 );
	}
}

static void GatherGridTreeSurfaceLists()
{
	int index;
	GridTreeNode *n;
	triSurf_t *list;
	triSurf_t *tail;
	for ( index = 1; index < WINDING_TREE_NODE_COUNT; index++ )
	{
		n = &gridTreeGlob.root[index];
		list = n->list;
		if ( !list ) continue;
		n->list = NULL;
		tail = list;
		while ( tail->gridTreeNext ) tail = tail->gridTreeNext;
		tail->gridTreeNext = gridTreeGlob.root->list;
		if ( tail->gridTreeNext ) tail->gridTreeNext->gridTreePrev = tail;
		gridTreeGlob.root->list = list;
	}
	assert( gridTreeGlob.root->list == NULL || gridTreeGlob.root->list->gridTreePrev == NULL );
}

void BuildGridTreeSurfaceLists()
{
	if ( !gridTreeGlob.rootOnly )
	{
		GatherGridTreeSurfaceLists();
		BuildGridTreeSurfaceLists_r( 0, gridTreeGlob.mins, gridTreeGlob.maxs, 0 );
	}
}

static void ForEachTriSurfInBounds_r( const vec3_t mins, const vec3_t maxs, int nodeIndex, int depth, void (*callback)( triSurf_t *surf ) )
{
	GridTreeNode *n;
	triSurf_t *surf;
	triSurf_t *ptr;
	int axis;
	n = &gridTreeGlob.root[nodeIndex];
	for ( surf = n->list; surf; surf = ptr )
	{
		ptr = surf->gridTreeNext;
		if ( !BoundsOverlap( surf->mins, surf->maxs, mins, maxs ) ) continue;
		callback( surf );
	}
	if ( depth == WINDING_TREE_LEAF_DEPTH || gridTreeGlob.rootOnly ) return;
	axis = gridTreeAxis[depth];
	if ( mins[axis] <= n->dist[SIDE_FRONT] ) ForEachTriSurfInBounds_r( mins, maxs, GridTreeChild( nodeIndex, SIDE_BACK ), depth + 1, callback );
	if ( maxs[axis] >= n->dist[SIDE_BACK] ) ForEachTriSurfInBounds_r( mins, maxs, GridTreeChild( nodeIndex, SIDE_FRONT ), depth + 1, callback );
}

void ForEachTriSurfInBounds( const vec3_t mins, const vec3_t maxs, void (*callback)( triSurf_t *surf ) )
{
	ForEachTriSurfInBounds_r( mins, maxs, 0, 0, callback );
}

static bool GridTreeLineOfSight_r( const vec3_t start, const vec3_t end, const vec3_t clippedStart, const vec3_t clippedEnd, int nodeIndex, int depth, void *context, bool (*callback)( const triSurf_t *light, const vec3_t start, const vec3_t end, void *context ) )
{
	vec3_t mins;
	vec3_t maxs;
	GridTreeNode *node;
	triSurf_t *curSurf;
	triSurf_t *next;
	int axis;
	float delta;
	float fraction;
	vec3_t backEnd;
	vec3_t frontStart;
	Vec3Copy( clippedStart, mins );
	Vec3Copy( clippedStart, maxs );
	AddPointToBounds( clippedEnd, mins, maxs );
	for ( ;; )
	{
		node = &gridTreeGlob.root[nodeIndex];
		for ( curSurf = node->list; curSurf; curSurf = next )
		{
			next = curSurf->gridTreeNext;
			if ( !BoundsOverlap( curSurf->mins, curSurf->maxs, mins, maxs ) ) continue;
			if ( !callback( curSurf, start, end, context ) ) return false;
		}
		if ( depth == WINDING_TREE_LEAF_DEPTH || gridTreeGlob.rootOnly ) return true;
		axis = gridTreeAxis[depth];
		depth++;
		if ( maxs[axis] <= node->dist[SIDE_BACK] ) nodeIndex = GridTreeChild( nodeIndex, SIDE_BACK );
		else if ( mins[axis] >= node->dist[SIDE_FRONT] ) nodeIndex = GridTreeChild( nodeIndex, SIDE_FRONT );
		else
		{
			delta = end[axis] - start[axis];
			if ( I_fabs( delta ) > 0.0001 )
			{
				fraction = (node->dist[SIDE_FRONT] - start[axis]) / delta;
				Vec3Lerp( start, end, fraction, backEnd );
				fraction = (node->dist[SIDE_BACK] - start[axis]) / delta;
				Vec3Lerp( start, end, fraction, frontStart );
			}
			else
			{
				Vec3Copy( clippedEnd, backEnd );
				Vec3Copy( clippedStart, frontStart );
			}
			backEnd[axis] = node->dist[SIDE_FRONT];
			frontStart[axis] = node->dist[SIDE_BACK];
			if ( start[axis] < end[axis] )
			{
				if ( !GridTreeLineOfSight_r( start, end, clippedStart, backEnd, GridTreeChild( nodeIndex, SIDE_BACK ), depth, context, callback ) ) return false;
				return GridTreeLineOfSight_r( start, end, frontStart, clippedEnd, GridTreeChild( nodeIndex, SIDE_FRONT ), depth, context, callback );
			}
			else
			{
				if ( !GridTreeLineOfSight_r( start, end, clippedStart, frontStart, GridTreeChild( nodeIndex, SIDE_FRONT ), depth, context, callback ) ) return false;
				return GridTreeLineOfSight_r( start, end, backEnd, clippedEnd, GridTreeChild( nodeIndex, SIDE_BACK ), depth, context, callback );
			}
		}
	}
}

bool GridTreeLineOfSight( const vec3_t start, const vec3_t end, void *context, bool (*callback)( const triSurf_t *surf, const vec3_t start, const vec3_t end, void *context ) )
{
	return GridTreeLineOfSight_r( start, end, start, end, 0, 0, context, callback );
}

static int CountTriSurfsInBounds_r( const vec3_t mins, const vec3_t maxs, int nodeIndex, int depth, int maxCount )
{
	GridTreeNode *n;
	triSurf_t *surf;
	int count;
	int majorAxis;
	count = 0;
	n = &gridTreeGlob.root[nodeIndex];
	for ( surf = n->list; surf; surf = surf->gridTreeNext )
	{
		if ( !BoundsOverlap( surf->mins, surf->maxs, mins, maxs ) ) continue;
		count++;
		if ( count > maxCount ) return count;
	}
	if ( depth == WINDING_TREE_LEAF_DEPTH || gridTreeGlob.rootOnly ) return count;
	majorAxis = gridTreeAxis[depth];
	if ( mins[majorAxis] <= n->dist[SIDE_FRONT] )
	{
		count += CountTriSurfsInBounds_r( mins, maxs, GridTreeChild( nodeIndex, SIDE_BACK ), depth + 1, maxCount - count );
		if ( count > maxCount ) return count;
	}
	if ( maxs[majorAxis] >= n->dist[SIDE_BACK] ) count += CountTriSurfsInBounds_r( mins, maxs, GridTreeChild( nodeIndex, SIDE_FRONT ), depth + 1, maxCount - count );
	return count;
}

int CountTriSurfsInBounds( const vec3_t mins, const vec3_t maxs, int maxCount )
{
	return CountTriSurfsInBounds_r( mins, maxs, 0, 0, maxCount );
}

void AllocGridTree()
{
	assert( gridTreeGlob.root == NULL );
	gridTreeGlob.root = new GridTreeNode[WINDING_TREE_NODE_COUNT];
}

void FreeGridTree()
{
	assert( gridTreeGlob.root );
	delete[] gridTreeGlob.root;
	gridTreeGlob.root = NULL;
}
