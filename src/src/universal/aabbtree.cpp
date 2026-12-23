#include "../../common/cmdlib.h"
#include "../../common/mathlib.h"
#include "com_math.h"

#include "assertive.h"
#include "aabbtree.h"
#include <float.h>
#include <limits.h>

static int		aabbTreeCount;
static float	*sortedMaxs = NULL;
static float	*sortedMins = NULL;
static float	*sortedCoplanar = NULL;


static void CreateAabbSubTrees( GenericAabbTree *parent, const GenericAabbTreeOptions *options, int *indices, int first, int count );

static int compare_floats( const void *a, const void *b )
{
	float delta = *(const float *)a - *(const float *)b;
	if ( delta < 0 )
		return -1;
	else
		return delta > 0 ? 1 : 0;
}

static int PickAabbSplitPlane( float ( *mins )[3], float ( *maxs )[3], int *remap, int count, int *chosenAxis, float *chosenDist )
{
	float	globalMins[3];
	float	globalMaxs[3];
	int		axisBias[3];
	int		i;
	int		bestHeuristic;
	int		smallestAxis;
	int		axisIndex;
	int		minMaxCount;
	int		coplanarCount;
	int		sideBackCount;
	int		sideFrontCount;
	int		sideSplitCount;
	int		sideOnCount;
	int		minIndex;
	int		maxIndex;
	int		onIndex;
	int		prevMinCount;
	int		prevOnCount;
	float	nextDist;
	float	dist;
	int		heuristic;

	ClearBounds( globalMins, globalMaxs );
	for ( i = 0; i < count; i++ )
		ExpandBounds( mins[remap[i]], maxs[remap[i]], globalMins, globalMaxs );
	smallestAxis = 0;
	if ( globalMaxs[1] - globalMins[1] < globalMaxs[0] - globalMins[0] )
		smallestAxis = 1;
	if ( globalMaxs[2] - globalMins[2] < globalMaxs[smallestAxis] - globalMins[smallestAxis] )
		smallestAxis = 2;
	for ( i = 0; i < 3; i++ )
		axisBias[i] = FastCeil( ( globalMaxs[i] - globalMins[i] + 1.0f ) * 10.0f / ( globalMaxs[smallestAxis] - globalMins[smallestAxis] + 1.0f ) );
	bestHeuristic = INT_MIN;
	for ( axisIndex = 0; axisIndex < 3; axisIndex++ )
	{
		minMaxCount = 0;
		coplanarCount = 0;
		for ( i = 0; i < count; i++ )
		{
			if ( mins[remap[i]][axisIndex] == maxs[remap[i]][axisIndex] )
			{
				sortedCoplanar[coplanarCount++] = mins[remap[i]][axisIndex];
			}
			else
			{
				sortedMins[minMaxCount] = mins[remap[i]][axisIndex];
				sortedMaxs[minMaxCount] = maxs[remap[i]][axisIndex];
				minMaxCount++;
			}
		}
		qsort( sortedMins, minMaxCount, sizeof( float ), compare_floats );
		qsort( sortedMaxs, minMaxCount, sizeof( float ), compare_floats );
		qsort( sortedCoplanar, coplanarCount, sizeof( float ), compare_floats );
		sideFrontCount = 0;
		sideBackCount = count;
		sideSplitCount = 0;
		sideOnCount = 0;
		minIndex = 0;
		maxIndex = 0;
		onIndex = 0;
		prevMinCount = 0;
		prevOnCount = 0;
		nextDist = I_fmin( sortedMins[0], sortedCoplanar[0] );
		while ( nextDist < FLT_MAX )
		{
			dist = nextDist;
			nextDist = FLT_MAX;
			sideSplitCount += prevMinCount;
			sideBackCount -= prevMinCount;
			prevMinCount = 0;
			while ( minIndex < minMaxCount && sortedMins[minIndex] == dist )
			{
				prevMinCount++;
				minIndex++;
			}
			if ( minIndex < minMaxCount && sortedMins[minIndex] < nextDist )
				nextDist = sortedMins[minIndex];
			while ( maxIndex < minMaxCount && sortedMaxs[maxIndex] == dist )
			{
				sideFrontCount++;
				sideSplitCount--;
				maxIndex++;
			}
			if ( maxIndex < minMaxCount && sortedMaxs[maxIndex] < nextDist )
				nextDist = sortedMaxs[maxIndex];
			sideFrontCount += prevOnCount;
			sideOnCount -= prevOnCount;
			prevOnCount = 0;
			while ( onIndex < coplanarCount && sortedCoplanar[onIndex] == dist )
			{
				prevOnCount++;
				onIndex++;
			}
			sideOnCount += prevOnCount;
			sideBackCount -= prevOnCount;
			if ( onIndex < coplanarCount && sortedCoplanar[onIndex] < nextDist )
				nextDist = sortedCoplanar[onIndex];
			assert( sideFrontCount + sideBackCount + sideSplitCount + sideOnCount == count );
			assert( sideFrontCount >= 0 );
			assert( sideBackCount >= 0 );
			assert( sideSplitCount >= 0 );
			assert( sideOnCount >= 0 );
			if ( sideFrontCount > 1 && sideBackCount > 1 )
			{
				heuristic = count - abs( sideFrontCount - sideBackCount ) - sideOnCount - 4 * sideSplitCount + axisBias[axisIndex];
				if ( sideOnCount == 0 && sideSplitCount == 0 && prevMinCount == 0 )
					heuristic += FastRound( nextDist - dist );
				if ( heuristic > bestHeuristic )
				{
					bestHeuristic = heuristic;
					*chosenAxis = axisIndex;
					if ( sideOnCount == 0 && sideSplitCount == 0 && prevMinCount == 0 )
						*chosenDist = ( dist + nextDist ) * 0.5f;
					else
						*chosenDist = dist;
				}
			}
		}
	}
	if ( bestHeuristic == INT_MIN )
		return 0;
	return 1;
}

static float AddedVolume( const float addedmins[3], const float addedmaxs[3], const float mins[3], const float maxs[3] )
{
	float	expandedMins[3];
	float	expandedMaxs[3];
	float	expandedVolume;
	float	baseVolume;

	Vec3Copy( mins, expandedMins );
	Vec3Copy( maxs, expandedMaxs );
	ExpandBounds( addedmins, addedmaxs, expandedMins, expandedMaxs );
	expandedVolume = ( expandedMaxs[0] - expandedMins[0] ) * ( expandedMaxs[1] - expandedMins[1] ) * ( expandedMaxs[2] - expandedMins[2] );
	baseVolume = ( maxs[0] - mins[0] ) * ( maxs[1] - mins[1] ) * ( maxs[2] - mins[2] );
	return expandedVolume - baseVolume;
}

static int SplitAabbTree( int count, const GenericAabbTreeOptions *options, int *remap, int *midStart, int *lastStart )
{
	int		bot, top, mid;
	float	( *mins )[3];
	float	( *maxs )[3];
	int		splitAxis;
	float	splitDist;
	float	bounds[2][2][3];
	int		swapCache;

	mins = options->mins;
	maxs = options->maxs;
	if ( !PickAabbSplitPlane( mins, maxs, remap, count, &splitAxis, &splitDist ) )
		return 0;

	ClearBounds( bounds[0][0], bounds[0][1] );
	ClearBounds( bounds[1][0], bounds[1][1] );

	bot = 0;
	top = count - 1;
	while ( bot <= top )
	{
		while ( bot <= top && maxs[remap[bot]][splitAxis] <= splitDist && mins[remap[bot]][splitAxis] < splitDist )
		{
			ExpandBounds( mins[remap[bot]], maxs[remap[bot]], bounds[0][0], bounds[0][1] );
			bot++;
		}
		while ( bot <= top && mins[remap[top]][splitAxis] >= splitDist && maxs[remap[top]][splitAxis] > splitDist )
		{
			ExpandBounds( mins[remap[top]], maxs[remap[top]], bounds[1][0], bounds[1][1] );
			top--;
		}
		if ( bot > top )
			break;
		if ( ( mins[remap[bot]][splitAxis] >= splitDist && maxs[remap[bot]][splitAxis] > splitDist )
			|| ( maxs[remap[top]][splitAxis] <= splitDist && mins[remap[top]][splitAxis] < splitDist ) )
		{
			swapCache = remap[bot];
			remap[bot] = remap[top];
			remap[top] = swapCache;
			continue;
		}
		for ( mid = bot; mid < top; mid++ )
		{
			if ( mins[remap[mid]][splitAxis] >= splitDist && maxs[remap[mid]][splitAxis] > splitDist )
			{
				swapCache = remap[mid];
				remap[mid] = remap[top];
				remap[top] = swapCache;
				break;
			}
			else if ( maxs[remap[mid]][splitAxis] <= splitDist && mins[remap[mid]][splitAxis] < splitDist )
			{
				swapCache = remap[mid];
				remap[mid] = remap[bot];
				remap[bot] = swapCache;
				break;
			}
		}
		if ( mid == top )
			break;
	}

	if ( bot <= top )
	{
		if ( bot < options->minItemsPerLeaf || top - bot + 1 < options->minItemsPerLeaf || count - top - 1 < options->minItemsPerLeaf )
		{
			while ( bot <= top )
			{
				while ( bot <= top
					&& AddedVolume( mins[remap[bot]], maxs[remap[bot]], bounds[0][0], bounds[0][1] )
						<= AddedVolume( mins[remap[bot]], maxs[remap[bot]], bounds[1][0], bounds[1][1] ) )
				{
					ExpandBounds( mins[remap[bot]], maxs[remap[bot]], bounds[0][0], bounds[0][1] );
					bot++;
				}
				while ( bot <= top
					&& AddedVolume( mins[remap[top]], maxs[remap[top]], bounds[1][0], bounds[1][1] )
						<= AddedVolume( mins[remap[top]], maxs[remap[top]], bounds[0][0], bounds[0][1] ) )
				{
					ExpandBounds( mins[remap[top]], maxs[remap[top]], bounds[1][0], bounds[1][1] );
					top--;
				}
				if ( bot < top )
				{
					swapCache = remap[bot];
					remap[bot] = remap[top];
					remap[top] = swapCache;
					bot++;
					top--;
				}
				else if ( bot == top )
				{
					if ( bot + bot < count )
						bot++;
					else
						top--;
				}
			}
		}
	}

	if ( !bot || bot == count )
		return 0;

	*midStart = bot;
	*lastStart = top + 1;
	return 1;
}

static GenericAabbTree *AllocAabbTreeNode( const GenericAabbTreeOptions *options )
{
	if ( aabbTreeCount == options->maxNodes )
		Error( "More than %i AABB nodes needed\n", options->maxNodes );

	aabbTreeCount++;
	return &options->nodes[aabbTreeCount - 1];
}

static void BuildAabbTree_r( GenericAabbTree *tree, const GenericAabbTreeOptions *options, int *remap )
{
	int				midStart, lastStart;
	GenericAabbTree	*subtree;
	int				childIndex;

	assert( tree->itemCount );

	tree->firstChild = aabbTreeCount;
	tree->childCount = 0;

	if ( tree->itemCount <= options->maxLeafItems )
		return;

	if ( !SplitAabbTree( tree->itemCount, options, remap, &midStart, &lastStart ) )
		return;

	subtree = &options->nodes[aabbTreeCount];
	sanityCheck( tree->firstChild == aabbTreeCount );
	CreateAabbSubTrees( tree, options, remap, 0, midStart );
	if ( midStart < lastStart )
		CreateAabbSubTrees( tree, options, remap, midStart, lastStart - midStart );
	CreateAabbSubTrees( tree, options, remap, lastStart, tree->itemCount - lastStart );
	tree->childCount = aabbTreeCount - tree->firstChild;
	for ( childIndex = 0; childIndex < tree->childCount; childIndex++ )
		BuildAabbTree_r( &subtree[childIndex], options, remap + subtree[childIndex].firstItem - tree->firstItem );
}

static void CreateAabbSubTrees( GenericAabbTree *parent, const GenericAabbTreeOptions *options, int *indices, int first, int count )
{
	int				midStart;
	int				lastStart;
	GenericAabbTree	*child;

	if ( count > options->maxLeafItems && SplitAabbTree( count, options, indices + first, &midStart, &lastStart ) )
	{
		child = AllocAabbTreeNode( options );
		child->firstItem = parent->firstItem + first;
		child->itemCount = midStart;
		if ( midStart < lastStart )
		{
			child = AllocAabbTreeNode( options );
			child->firstItem = parent->firstItem + first + midStart;
			child->itemCount = lastStart - midStart;
		}
		child = AllocAabbTreeNode( options );
		child->firstItem = parent->firstItem + first + lastStart;
		child->itemCount = count - lastStart;
	}
	else
	{
		child = AllocAabbTreeNode( options );
		child->firstItem = parent->firstItem + first;
		child->itemCount = count;
	}
}

int BuildAabbTree( const GenericAabbTreeOptions *options )
{
	int		remapBuffer[4096];
	float	sortedBounds[3][4096];
	int		*remap;
	int		itemIndex;
	unsigned char	*itemCopies;
	float	( *boundCopies )[3];

	if ( (unsigned)options->itemCount <= sizeof( remapBuffer ) / sizeof( remapBuffer[0] ) )
	{
		remap = remapBuffer;
		sortedMins = sortedBounds[0];
		sortedMaxs = sortedBounds[1];
		sortedCoplanar = sortedBounds[2];
	}
	else
	{
		remap = new int[options->itemCount];
		sortedMins = new float[options->itemCount];
		sortedMaxs = new float[options->itemCount];
		sortedCoplanar = new float[options->itemCount];
	}
	for ( itemIndex = 0; itemIndex < options->itemCount; itemIndex++ )
		remap[itemIndex] = itemIndex;
	options->nodes[0].firstItem = 0;
	options->nodes[0].itemCount = options->itemCount;
	aabbTreeCount = 1;
	BuildAabbTree_r( options->nodes, options, remap );
	itemCopies = new unsigned char[options->itemCount * options->itemSize];
	memcpy( itemCopies, options->items, options->itemCount * options->itemSize );
	for ( itemIndex = 0; itemIndex < options->itemCount; itemIndex++ )
		memcpy( (unsigned char *)options->items + itemIndex * options->itemSize, itemCopies + remap[itemIndex] * options->itemSize, options->itemSize );
	delete[] itemCopies;
	if ( options->reorderBounds )
	{
		boundCopies = new float[options->itemCount][3];
		memcpy( boundCopies, options->mins, options->itemCount * sizeof( *boundCopies ) );
		for ( itemIndex = 0; itemIndex < options->itemCount; itemIndex++ )
			Vec3Copy( boundCopies[remap[itemIndex]], options->mins[itemIndex] );
		memcpy( boundCopies, options->maxs, options->itemCount * sizeof( *boundCopies ) );
		for ( itemIndex = 0; itemIndex < options->itemCount; itemIndex++ )
			Vec3Copy( boundCopies[remap[itemIndex]], options->maxs[itemIndex] );
		delete[] boundCopies;
	}
	if ( remap != remapBuffer )
	{
		delete[] remap;
		delete[] sortedMins;
		delete[] sortedMaxs;
		delete[] sortedCoplanar;
	}
	return aabbTreeCount;
}
