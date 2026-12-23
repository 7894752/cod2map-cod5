#include "cmdlib.h"
#include "brush_edges.h"
#include "../src/universal/com_math.h"
#include "../src/universal/com_vector.h"
#include "../src/universal/assertive.h"

struct search_node_s
{
	const SimplePlaneIntersection *edge;
	int plane;
	int depth;
	search_node_s *prevNode;
};

static adjacencyWinding_t *AllocAdjacencyWinding( int count )
{
	int size = sizeof(int) * count + sizeof(int);
	adjacencyWinding_t *w = (adjacencyWinding_t *)malloc( size );
	if ( !w )
		Error( "out of memory: adjacencyWinding_t\n" );
	memset( w, 0, size );
	return w;
}

void FreeAdjacencyWinding( adjacencyWinding_t *w )
{
	if ( w->numsides == 0xdeaddead )
		Error( "FreeWinding: freed a freed winding" );
	w->numsides = 0xdeaddead;
	free( w );
}

adjacencyWinding_t *CopyAdjacencyWinding( const adjacencyWinding_t *w )
{
	adjacencyWinding_t *c;
	int size;
	assert( w );
	c = AllocAdjacencyWinding( w->numsides );
	size = sizeof(int) * w->numsides + sizeof(int);
	memcpy( c, w, size );
	return c;
}

static void ReverseAdjacencyWinding( adjacencyWinding_t *w )
{
	int swapTemp;
	int *start = w->sides;
	int *end = &w->sides[w->numsides-1];
	while ( start < end )
	{
		swapTemp = *start;
		*start = *end;
		*end = swapTemp;
		--end;
		++start;
	}
}

static float RepresentativeTriangleFromWinding( const vec3_t *xyz, int pointCount, const vec3_t normal, int *i0, int *i1, int *i2 )
{
	int i, j, k;
	float area, areaBest;
	vec3_t va, vb, vc;
	*i0 = 0;
	*i1 = 1;
	*i2 = 2;
	areaBest = 0;
	for ( k = 2; k < pointCount; ++k )
	{
		for ( j = 1; j < k; ++j )
		{
			Vec3Sub( xyz[k], xyz[j], vb );
			for ( i = 0; i < j; ++i )
			{
				Vec3Sub( xyz[i], xyz[j], va );
				Vec3Cross( va, vb, vc );
				area = fabs( Vec3Dot( vc, normal ) );
				if ( area > areaBest )
				{
					areaBest = area;
					*i0 = i;
					*i1 = j;
					*i2 = k;
				}
			}
		}
	}
	return areaBest;
}

static bool IntAlreadyInList( const int *list, int listCount, int value )
{
	for ( int listIndex = 0; listIndex < listCount; ++listIndex )
	{
		if ( list[listIndex] == value )
			return true;
	}
	return false;
}

static int GetPointListAllowDupes( int planeIndex, const SimplePlaneIntersection *pts, int ptCount, const SimplePlaneIntersection **xyz, int xyzLimit )
{
	int xyzCount = 0;
	int ptIndex;
	for ( ptIndex = 0; ptIndex < ptCount; ++ptIndex )
	{
		if ( planeIndex != pts[ptIndex].planeIndex[0] && planeIndex != pts[ptIndex].planeIndex[1] && planeIndex != pts[ptIndex].planeIndex[2] )
			continue;
		if ( xyzCount == xyzLimit )
			return 0;
		xyz[xyzCount] = &pts[ptIndex];
		++xyzCount;
	}
	return xyzCount;
}

static bool IsPtFormedByThisPlane( int plane, const SimplePlaneIntersection *pt )
{
	if ( pt->planeIndex[0] == plane )
		return true;
	if ( pt->planeIndex[1] == plane )
		return true;
	if ( pt->planeIndex[2] == plane )
		return true;
	return false;
}

static bool PlaneInCommonExcluding( const SimplePlaneIntersection *pt1, const SimplePlaneIntersection *pt2, int excludePlane, int *result )
{
	int i, j;
	for ( i = 0; i < 3; ++i )
	{
		for ( j = 0; j < 3; ++j )
		{
			if ( pt1->planeIndex[i] == pt2->planeIndex[j] && pt1->planeIndex[i] != excludePlane )
			{
				*result = pt1->planeIndex[i];
				return true;
			}
		}
	}
	return false;
}

static int SecondPlane( const SimplePlaneIntersection *point, int plane )
{
	for ( int planeIndex = 0; planeIndex < 3; ++planeIndex )
	{
		if ( point->planeIndex[planeIndex] != plane )
			return point->planeIndex[planeIndex];
	}
	assertFail( "all planes identical" );
	return -1;
}

static int ThirdPlane( const SimplePlaneIntersection *point, int plane1, int plane2 )
{
	for ( int planeIndex = 0; planeIndex < 3; ++planeIndex )
	{
		if ( point->planeIndex[planeIndex] != plane1 && point->planeIndex[planeIndex] != plane2 )
			return point->planeIndex[planeIndex];
	}
	assertFail( "no third plane" );
	return -1;
}

static const SimplePlaneIntersection **NextPointFormedByThisPlane( int planeIndex, const SimplePlaneIntersection **begin, const SimplePlaneIntersection **end )
{
	for ( ; begin != end; ++begin )
	{
		if ( IsPtFormedByThisPlane( planeIndex, *begin ) )
			break;
	}
	return begin;
}

static int NumberOfOccurancesOfPlane( int planeIndex, const SimplePlaneIntersection **pts, int ptCount )
{
	assert( pts );
	if ( !ptCount )
		return 0;
	const SimplePlaneIntersection **end = pts + ptCount;
	int occurances = 0;
	pts = NextPointFormedByThisPlane( planeIndex, pts, end );
	while ( pts != end )
	{
		++occurances;
		pts = NextPointFormedByThisPlane( planeIndex, pts+1, end );
	}
	return occurances;
}

static bool FindCycleBFS( int basePlane, const SimplePlaneIntersection **pts, int ptsCount, const SimplePlaneIntersection *start, const SimplePlaneIntersection *end, int connectingPlane, const SimplePlaneIntersection **resultCycle, int *resultCycleCount )
{
	search_node_s queue[1024];
	const SimplePlaneIntersection **ptsIter, **endIter;
	int queueTail, queueHead, neighbor, dupCheckIndex, cycleIndex, goalPlane;
	search_node_s *node;
	assert( IsPtFormedByThisPlane( connectingPlane, start ) );
	assert( IsPtFormedByThisPlane( connectingPlane, end ) );
	queue[0].edge = start;
	queue[0].plane = ThirdPlane( start, basePlane, connectingPlane );
	queue[0].depth = 1;
	queue[0].prevNode = NULL;
	queueTail = 0;
	queueHead = 1;
	goalPlane = ThirdPlane( end, basePlane, connectingPlane );
	for ( ; queueHead > queueTail; ++queueTail )
	{
		endIter = pts + ptsCount;
		for ( ptsIter = NextPointFormedByThisPlane( queue[queueTail].plane, pts, endIter ); ptsIter != endIter; ptsIter = NextPointFormedByThisPlane( queue[queueTail].plane, ptsIter+1, endIter ) )
		{
			neighbor = ThirdPlane( *ptsIter, basePlane, queue[queueTail].plane );
			if ( neighbor == connectingPlane )
				continue;
			for ( dupCheckIndex = 0; dupCheckIndex < queueHead; ++dupCheckIndex )
			{
				if ( queue[dupCheckIndex].plane == neighbor )
					break;
			}
			if ( dupCheckIndex < queueHead )
				continue;
			bcassert( queueHead, ARRAY_COUNT( queue ) );
			queue[queueHead].edge = *ptsIter;
			queue[queueHead].plane = neighbor;
			queue[queueHead].depth = queue[queueTail].depth + 1;
			queue[queueHead].prevNode = &queue[queueTail];
			++queueHead;
			if ( neighbor == goalPlane )
				goto findPathSuccess;
		}
	}
	*resultCycleCount = 0;
	return false;

findPathSuccess:
	node = &queue[queueHead-1];
	sanityCheck( node->plane == goalPlane );
	*resultCycleCount = node->depth + 1;
	cycleIndex = node->depth;
	for ( ; node; node = node->prevNode )
	{
		resultCycle[cycleIndex] = node->edge;
		--cycleIndex;
	}
	sanityCheck( cycleIndex == 0 );
	resultCycle[0] = end;
	return true;
}

static int RemovePtsWithPlanesThatOccurLessThanTwice( const SimplePlaneIntersection **pts, int ptsCount )
{
	int ptsIndex = 0;
	while ( ptsIndex < ptsCount )
	{
		if ( NumberOfOccurancesOfPlane( pts[ptsIndex]->planeIndex[0], pts, ptsCount ) < 2 || NumberOfOccurancesOfPlane( pts[ptsIndex]->planeIndex[1], pts, ptsCount ) < 2 || NumberOfOccurancesOfPlane( pts[ptsIndex]->planeIndex[2], pts, ptsCount ) < 2 )
		{
			memmove( &pts[ptsIndex], &pts[ptsIndex+1], sizeof(*pts) * (ptsCount-ptsIndex-1) );
			--ptsCount;
			ptsIndex = 0;
		}
		else
			++ptsIndex;
	}
	return ptsIndex;
}

static const SimplePlaneIntersection *RemoveNextPointFormedByThisPlane( int planeIndex, const SimplePlaneIntersection **begin, const SimplePlaneIntersection **end )
{
	begin = NextPointFormedByThisPlane( planeIndex, begin, end );
	if ( begin == end )
		return NULL;
	const SimplePlaneIntersection *returnVal = *begin;
	memmove( begin, begin+1, sizeof(*begin) * (end-(begin+1)) );
	return returnVal;
}

static int GetPtsFormedByPlane( int planeIndex, const SimplePlaneIntersection **pts, int ptCount, const SimplePlaneIntersection **result, int maxResults )
{
	assert( pts );
	assert( result );
	if ( !ptCount )
		return 0;
	const SimplePlaneIntersection **end = pts + ptCount;
	int occurances = 0;
	pts = NextPointFormedByThisPlane( planeIndex, pts, end );
	while ( pts != end )
	{
		assert( occurances < maxResults );
		result[occurances] = *pts;
		++occurances;
		pts = NextPointFormedByThisPlane( planeIndex, pts+1, end );
	}
	return occurances;
}

static float CyclePerimiter( const SimplePlaneIntersection **pts, int ptsCount )
{
	assert( ptsCount > 2 );
	int ptsIndex;
	float perimiter = Vec3Distance( pts[0]->xyz, pts[ptsCount-1]->xyz );
	for ( ptsIndex = 1; ptsIndex < ptsCount; ++ptsIndex )
		perimiter += Vec3Distance( pts[ptsIndex]->xyz, pts[ptsIndex-1]->xyz );
	return perimiter;
}

static bool IsConvex( const vec3_t *pts, unsigned int ptCount )
{
	unsigned int ptIndex1, ptIndex2, ptIndex3;
	vec3_t edge1, edge2, normal, normal2;
	float normalMag;
	assert( ptCount > 2 );
	ptIndex2 = ptCount - 1;
	ptIndex1 = ptIndex2 - 1;
	for ( ptIndex3 = 0; ptIndex3 < ptCount; ptIndex1 = ptIndex2, ptIndex2 = ptIndex3, ++ptIndex3 )
	{
		Vec3Sub( pts[ptIndex2], pts[ptIndex1], edge1 );
		Vec3Sub( pts[ptIndex3], pts[ptIndex2], edge2 );
		assert( Vec3LengthSq( edge1 ) > 0 );
		assert( Vec3LengthSq( edge2 ) > 0 );
		Vec3Cross( edge1, edge2, normal );
		normalMag = Vec3Normalize( normal );
		if ( normalMag < 0.01 )
		{
			if ( Vec3Dot( edge1, edge2 ) < 0 )
				return false;
			else
				continue;
		}
		break;
	}
	for ( ptIndex1 = ptIndex2, ptIndex2 = ptIndex3, ++ptIndex3; ptIndex3 < ptCount; ptIndex1 = ptIndex2, ptIndex2 = ptIndex3, ++ptIndex3 )
	{
		Vec3Sub( pts[ptIndex2], pts[ptIndex1], edge1 );
		Vec3Sub( pts[ptIndex3], pts[ptIndex2], edge2 );
		assert( Vec3LengthSq( edge1 ) > 0 );
		assert( Vec3LengthSq( edge2 ) > 0 );
		Vec3Cross( edge1, edge2, normal2 );
		normalMag = Vec3Normalize( normal2 );
		if ( normalMag < 0.01 )
		{
			if ( Vec3Dot( edge1, edge2 ) < 0 )
				return false;
			else
				continue;
		}
		if ( Vec3Dot( normal, normal2 ) < 0.5 )
			return false;
	}
	return true;
}

static bool TestConvexWithoutNearPoints( const SimplePlaneIntersection **pts, unsigned int ptCount )
{
	vec3_t ptsCopy[1024];
	unsigned int ptIndex;
	for ( ptIndex = 0; ptIndex < ptCount; ++ptIndex )
		Vec3Copy( pts[ptIndex]->xyz, ptsCopy[ptIndex] );
	ptIndex = 1;
	while ( ptIndex < ptCount )
	{
		if ( Vec3DistanceSq( ptsCopy[ptIndex], ptsCopy[ptIndex-1] ) < 1.0 )
		{
			memmove( &ptsCopy[ptIndex], &ptsCopy[ptIndex+1], sizeof(*ptsCopy) * (ptCount-ptIndex-1) );
			--ptCount;
		}
		else
			++ptIndex;
	}
	if ( Vec3DistanceSq( ptsCopy[0], ptsCopy[ptCount-1] ) < 1.0 )
		--ptCount;
	if ( ptCount < 3 )
		return false;
	return IsConvex( ptsCopy, ptCount );
}

static bool CycleLess( bool isConvex1, bool isConvex2, float perimiter1, float perimiter2, int nodeCount1, int nodeCount2 )
{
	if ( isConvex1 )
	{
		if ( !isConvex2 )
			return false;
	}
	else if ( isConvex2 )
		return true;
	if ( perimiter1 < perimiter2 - 1.0 )
		return true;
	if ( perimiter2 < perimiter1 - 1.0 )
		return false;
	if ( nodeCount1 > nodeCount2 )
		return true;
	return false;
}

static int ChooseEdgeToRemove( int basePlane, int connectingPlane, const SimplePlaneIntersection **pts, int ptsCount, const SimplePlaneIntersection **edges )
{
	const SimplePlaneIntersection *cycle[3][1024];
	bool isCycle[3], isConvex[3];
	int cycleCount[3], bestCycleIndex, removePoint;
	float perimiter[3];
	isCycle[0] = FindCycleBFS( basePlane, pts, ptsCount, edges[0], edges[1], connectingPlane, cycle[0], &cycleCount[0] );
	isCycle[1] = FindCycleBFS( basePlane, pts, ptsCount, edges[0], edges[2], connectingPlane, cycle[1], &cycleCount[1] );
	isCycle[2] = FindCycleBFS( basePlane, pts, ptsCount, edges[1], edges[2], connectingPlane, cycle[2], &cycleCount[2] );
	assert( isCycle[0] && isCycle[1] && isCycle[2] );
	perimiter[0] = CyclePerimiter( cycle[0], cycleCount[0] );
	perimiter[1] = CyclePerimiter( cycle[1], cycleCount[1] );
	perimiter[2] = CyclePerimiter( cycle[2], cycleCount[2] );
	isConvex[0] = TestConvexWithoutNearPoints( cycle[0], cycleCount[0] );
	isConvex[1] = TestConvexWithoutNearPoints( cycle[1], cycleCount[1] );
	isConvex[2] = TestConvexWithoutNearPoints( cycle[2], cycleCount[2] );
	bestCycleIndex = 0;
	if ( CycleLess( isConvex[0], isConvex[1], perimiter[0], perimiter[1], cycleCount[0], cycleCount[1] ) )
		bestCycleIndex = 1;
	else
		bestCycleIndex = 0;
	if ( CycleLess( isConvex[bestCycleIndex], isConvex[2], perimiter[bestCycleIndex], perimiter[2], cycleCount[bestCycleIndex], cycleCount[2] ) )
		bestCycleIndex = 2;
	removePoint = 2-bestCycleIndex;
	return removePoint;
}

static int PartitionEdges( int basePlane, int connectingPlane, const SimplePlaneIntersection **pts, int ptsCount, const SimplePlaneIntersection **edges, int edgeCount, int *partition )
{
	const SimplePlaneIntersection *cycle[1024];
	int cycleCount, partitionCount = 1;
	int partitionIndex, partitionIndex2, nextEdgeIndex;
	const SimplePlaneIntersection *tempEdge;
	bool isCycle;
	partition[0] = 1;
	while ( partition[partitionCount-1] < edgeCount )
	{
		nextEdgeIndex = partition[partitionCount-1];
		for ( partitionIndex = 0; partitionIndex < partitionCount; ++partitionIndex )
		{
			isCycle = FindCycleBFS( basePlane, pts, ptsCount, edges[partition[partitionIndex]-1], edges[nextEdgeIndex], connectingPlane, cycle, &cycleCount );
			if ( isCycle )
			{
				if ( partitionIndex < partitionCount-1 )
				{
					tempEdge = edges[nextEdgeIndex];
					memmove( &edges[partition[partitionIndex]+1], &edges[partition[partitionIndex]], sizeof(*edges) * (nextEdgeIndex-partition[partitionIndex]) );
					edges[partition[partitionIndex]] = tempEdge;
				}
				for ( partitionIndex2 = partitionIndex; partitionIndex2 < partitionCount; ++partitionIndex2 )
					++partition[partitionIndex2];
				break;
			}
		}
		if ( partitionIndex == partitionCount )
		{
			partition[partitionCount] = nextEdgeIndex+1;
			++partitionCount;
		}
	}
	return partitionCount;
}

static int Remove( const SimplePlaneIntersection **pts, int ptsCount, const SimplePlaneIntersection *removePoint )
{
	int ptsIndex;
	for ( ptsIndex = 0; ptsIndex < ptsCount; ++ptsIndex )
	{
		if ( pts[ptsIndex] == removePoint )
			break;
	}
	if ( ptsIndex == ptsCount )
		return ptsCount;
	memmove( &pts[ptsIndex], &pts[ptsIndex+1], sizeof(*pts) * (ptsCount-ptsIndex-1) );
	--ptsCount;
	if ( ptsCount < 3 )
		return ptsCount;
	return RemovePtsWithPlanesThatOccurLessThanTwice( pts, ptsCount );
}

static int ReduceToACycle( int basePlane, const SimplePlaneIntersection **pts, int ptsCount )
{
	const SimplePlaneIntersection *edges[1024], *cycle[2][1024];
	int planeList[1024], partitions[1024];
	bool isConvex[2];
	int lastPartition, planeCount, planeIndex, ptsIndex1, edgeCount, partitionCount, partitionIndex, partitionSize, edgeOffset;
	bool isCycle[2];
	int cycleCount[2];
	float perimiter[2];
	ptsCount = RemovePtsWithPlanesThatOccurLessThanTwice( pts, ptsCount );
	if ( ptsCount < 3 )
		return ptsCount;
	planeCount = 0;
	for ( ptsIndex1 = 0; ptsIndex1 < ptsCount; ++ptsIndex1 )
	{
		for ( planeIndex = 0; planeIndex < 3; ++planeIndex )
		{
			if ( basePlane != pts[ptsIndex1]->planeIndex[planeIndex] && !IntAlreadyInList( planeList, planeCount, pts[ptsIndex1]->planeIndex[planeIndex] ) )
			{
				bcassert( planeCount, ARRAY_COUNT( planeList ) );
				planeList[planeCount] = pts[ptsIndex1]->planeIndex[planeIndex];
				++planeCount;
			}
		}
	}
	sanityCheck( planeCount > 2 );
	for ( planeIndex = 0; planeIndex < planeCount; ++planeIndex )
	{
		edgeCount = GetPtsFormedByPlane( planeList[planeIndex], pts, ptsCount, edges, ARRAY_COUNT( edges ) );
		while ( edgeCount > 2 )
		{
			partitionCount = PartitionEdges( basePlane, planeList[planeIndex], pts, ptsCount, edges, edgeCount, partitions );
			lastPartition = 0;
			for ( partitionIndex = 0; partitionIndex < partitionCount && partitionIndex < 2; lastPartition = partitions[partitionIndex], ++partitionIndex )
			{
				partitionSize = partitions[partitionIndex]-lastPartition;
				assert( partitionSize > 0 );
				if ( partitionSize == 1 )
				{
					ptsCount = Remove( pts, ptsCount, edges[lastPartition] );
					break;
				}
				if ( partitionSize > 2 )
				{
					edgeOffset = ChooseEdgeToRemove( basePlane, planeList[planeIndex], pts, ptsCount, &edges[lastPartition] );
					ptsCount = Remove( pts, ptsCount, edges[lastPartition+edgeOffset] );
					break;
				}
			}
			if ( partitionIndex == 2 )
			{
				assert( partitions[0] == 2 );
				assert( partitions[1] == 4 );
				isCycle[0] = FindCycleBFS( basePlane, pts, ptsCount, edges[0], edges[1], planeList[planeIndex], cycle[0], &cycleCount[0] );
				isCycle[1] = FindCycleBFS( basePlane, pts, ptsCount, edges[2], edges[3], planeList[planeIndex], cycle[1], &cycleCount[1] );
				assert( isCycle[0] && isCycle[1] );
				perimiter[0] = CyclePerimiter( cycle[0], cycleCount[0] );
				perimiter[1] = CyclePerimiter( cycle[1], cycleCount[1] );
				isConvex[0] = TestConvexWithoutNearPoints( cycle[0], cycleCount[0] );
				isConvex[1] = TestConvexWithoutNearPoints( cycle[1], cycleCount[1] );
				if ( CycleLess( isConvex[0], isConvex[1], perimiter[0], perimiter[1], cycleCount[0], cycleCount[1] ) )
				{
					ptsCount = Remove( pts, ptsCount, edges[0] );
					ptsCount = Remove( pts, ptsCount, edges[1] );
				}
				else
				{
					ptsCount = Remove( pts, ptsCount, edges[2] );
					ptsCount = Remove( pts, ptsCount, edges[3] );
				}
			}
			if ( ptsCount < 3 )
				return ptsCount;
			edgeCount = GetPtsFormedByPlane( planeList[planeIndex], pts, ptsCount, edges, ARRAY_COUNT( edges ) );
		}
	}
	return ptsCount;
}

static int NumberOfUniquePoints( const SimplePlaneIntersection **pts, int ptsCount )
{
	const SimplePlaneIntersection *ptsCopy[1024];
	int ptsIndex, ptsIndex2, uniqueCount;
	assert( pts );
	assert( ptsCount > 2 );
	uniqueCount = 0;
	for ( ptsIndex = 0; ptsIndex < ptsCount; ++ptsIndex )
	{
		for ( ptsIndex2 = 0; ptsIndex2 < uniqueCount; ++ptsIndex2 )
		{
			if ( Vec3CompareCustomEpsilon( pts[ptsIndex]->xyz, ptsCopy[ptsIndex2]->xyz, 0.01f ) )
				break;
		}
		if ( ptsIndex2 == uniqueCount )
		{
			ptsCopy[uniqueCount] = pts[ptsIndex];
			++uniqueCount;
		}
	}
	return uniqueCount;
}

adjacencyWinding_t *BuildBrushdAdjacencyWindingForSide( const char *filename, const vec3_t sideNormal, int basePlaneIndex, const SimplePlaneIntersection *InPts, int InPtCount, adjacencyWinding_t *optionalOutWinding, int optionalOutWindingCount )
{
	const SimplePlaneIntersection *pts[1024], *cycle[2][1024];
	adjacencyWinding_t *winding;
	vec3_t xyz[1024];
	vec4_t plane;
	int ptsCount, cycleIndex, cycleCount[2], planeIndex, i0, i1, i2;
	float perimiter0, perimiter1;
	bool isConvex[2], rv;
	ptsCount = GetPointListAllowDupes( basePlaneIndex, InPts, InPtCount, pts, ARRAY_COUNT( pts ) );
	if ( ptsCount < 3 )
		return NULL;
	if ( NumberOfUniquePoints( pts, ptsCount ) < 3 )
		return NULL;
	ptsCount = ReduceToACycle( basePlaneIndex, pts, ptsCount );
	if ( ptsCount < 3 )
		return NULL;
	cycleIndex = 0;
	while ( ptsCount )
	{
		--ptsCount;
		cycle[cycleIndex][0] = pts[ptsCount];
		cycleCount[cycleIndex] = 1;
		planeIndex = SecondPlane( cycle[cycleIndex][0], basePlaneIndex );
		while ( ptsCount )
		{
			cycle[cycleIndex][cycleCount[cycleIndex]] = RemoveNextPointFormedByThisPlane( planeIndex, pts, pts+ptsCount );
			if ( !cycle[cycleIndex][cycleCount[cycleIndex]] )
				break;
			planeIndex = ThirdPlane( cycle[cycleIndex][cycleCount[cycleIndex]], basePlaneIndex, planeIndex );
			--ptsCount;
			++cycleCount[cycleIndex];
		}
		sanityCheck( IsPtFormedByThisPlane( planeIndex, cycle[cycleIndex][0] ) );
		if ( cycleIndex > 0 )
		{
			perimiter0 = CyclePerimiter( cycle[0], cycleCount[0] );
			perimiter1 = CyclePerimiter( cycle[1], cycleCount[1] );
			isConvex[0] = TestConvexWithoutNearPoints( cycle[0], cycleCount[0] );
			isConvex[1] = TestConvexWithoutNearPoints( cycle[1], cycleCount[1] );
			if ( CycleLess( isConvex[0], isConvex[1], perimiter0, perimiter1, cycleCount[0], cycleCount[1] ) )
			{
				memcpy( cycle[0], cycle[1], sizeof(cycle[0][0]) * cycleCount[1] );
				cycleCount[0] = cycleCount[1];
			}
		}
		else
			cycleIndex = 1;
	}
	sanityCheck( cycleCount[0] > 2 );
	winding = NULL;
	if ( optionalOutWinding )
	{
		winding = optionalOutWinding;
		if ( optionalOutWindingCount < cycleCount[0] )
		{
			Com_PrintError( CON_CHANNEL_ERROR, "Brush face has too many edges. Approx pos(%7.2f,%7.2f,%7.2f). Map file %s.\n", InPts->xyz[0], InPts->xyz[1], InPts->xyz[2], filename ? filename : "" );
			return NULL;
		}
	}
	else
		winding = AllocAdjacencyWinding( cycleCount[0] );
	assert( winding );
	rv = PlaneInCommonExcluding( cycle[0][0], cycle[0][cycleCount[0]-1], basePlaneIndex, &winding->sides[0] );
	sanityCheck( rv );
	Vec3Copy( cycle[0][0]->xyz, xyz[0] );
	for ( winding->numsides = 1; winding->numsides < cycleCount[0]; ++winding->numsides )
	{
		winding->sides[winding->numsides] = ThirdPlane( cycle[0][winding->numsides-1], basePlaneIndex, winding->sides[winding->numsides-1] );
		Vec3Copy( cycle[0][winding->numsides]->xyz, xyz[winding->numsides] );
	}
	sanityCheck( winding->sides[0] == ThirdPlane( cycle[0][cycleCount[0]-1], basePlaneIndex, winding->sides[winding->numsides-1] ) );
	if ( RepresentativeTriangleFromWinding( xyz, winding->numsides, sideNormal, &i0, &i1, &i2 ) < 0.001f )
	{
		if ( !optionalOutWinding )
			FreeAdjacencyWinding( winding );
		return NULL;
	}
	PlaneFromPoints( plane, xyz[i0], xyz[i1], xyz[i2] );
	if ( Vec3Dot( plane, sideNormal ) < 0 )
		ReverseAdjacencyWinding( winding );
	return winding;
}
