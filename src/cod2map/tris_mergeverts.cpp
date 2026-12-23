/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "qbsp.h"
#include "tris.h"

// Merge nearby vertices using a rounded-position grid hash, snap them to the
// average position on a 1/1024 grid, and remove repeated points, spikes
// and repeated loops from indexed windings.

#define	MERGE_VERT_HASH_SIZE	0x4000
#define	MAX_WINDING_LOOPS		512

int RemoveWindingSpikes( int ptCount, int *indices );

static int mergeVertHash[MERGE_VERT_HASH_SIZE];

static bool LoopsMatch( int ptCount, const int *indices, int start0, int start1, int length );

static int HashGridPoint( int x, int y, int z )
{
	return (x * 40499 + y * 25031 + z * 15473) & (MERGE_VERT_HASH_SIZE - 1);
}

static int HashVert( float x, float y, float z )
{
	int ix = FastRound( x );
	int iy = FastRound( y );
	int iz = FastRound( z );
	return HashGridPoint( ix, iy, iz );
}

static const float *VertAtIndex( const float *baseVert, int vertIndex, unsigned int vertStride )
{
	return (const float *)((const byte *)baseVert + vertIndex * vertStride);
}

static const float *NextVert( const float *vert, unsigned int vertStride )
{
	return (const float *)((const byte *)vert + vertStride);
}

int *MergeCloseVerts( const float *baseVert, int coordCount, unsigned int vertStride, int vertCount, float epsilon )
{
	int			*vertRemap;
	int			*nextInBucketMap;
	int			vertIndex;
	int			offset;
	const float	*f;
	const float	*otherVert;
	int			hashIndex;
	int			minX, maxX, minY, maxY, minZ, maxZ;
	int			x;
	int			y;
	int			z;

	assertWithFloat( epsilon < 0.5f, epsilon );

	assert( baseVert );
	assertWithInt( coordCount == 2 || coordCount == 3, coordCount );
	assertWithInt( vertStride >= sizeof( baseVert[0] ) * coordCount, vertStride );
	assertWithInt( vertCount >= 0, vertCount );

	memset( mergeVertHash, -1, sizeof( mergeVertHash ) );
	vertRemap = new int[vertCount];
	nextInBucketMap = new int[vertCount];
	f = baseVert;
	for ( vertIndex = 0; vertIndex < vertCount; vertIndex++ )
	{
		if ( coordCount == 3 )
			hashIndex = HashVert( f[0], f[1], f[2] );
		else
			hashIndex = HashVert( f[0], f[1], 0.0f );
		nextInBucketMap[vertIndex] = mergeVertHash[hashIndex];
		mergeVertHash[hashIndex] = vertIndex;
		vertRemap[vertIndex] = vertIndex;

		minX = FastRound( f[0] - epsilon );
		maxX = FastRound( f[0] + epsilon );
		minY = FastRound( f[1] - epsilon );
		maxY = FastRound( f[1] + epsilon );
		if ( coordCount == 3 )
		{
			minZ = FastRound( f[2] - epsilon );
			maxZ = FastRound( f[2] + epsilon );
		}
		else
		{
			minZ = 0;
			maxZ = 0;
		}
		for ( z = minZ; z <= maxZ; z++ )
		{
			for ( y = minY; y <= maxY; y++ )
			{
				for ( x = minX; x <= maxX; x++ )
				{
					hashIndex = HashGridPoint( x, y, z );
					offset = mergeVertHash[hashIndex];
					if ( offset == vertIndex )
						offset = nextInBucketMap[offset];
					while ( offset >= 0 )
					{
						otherVert = VertAtIndex( baseVert, offset, vertStride );
						if ( VecNCompareCustomEpsilon( otherVert, f, epsilon, coordCount ) )
							vertRemap[vertIndex] = vertRemap[offset];
						offset = nextInBucketMap[offset];
					}
				}
			}
		}
		f = NextVert( f, vertStride );
	}
	delete[] nextInBucketMap;
	return vertRemap;
}

void FreeMergedVerts( int *vertRemap )
{
	delete[] vertRemap;
}

void SnapMergedVerts( float *baseVert, unsigned int vertStride, int vertCount, int originalVertCount, const int *indexMap )
{
	vec3_t		*sum;
	int			*addendCount;
	int			curVertIndex;
	int			mappedVertIndex;
	float		*pt;
	sum = new vec3_t[vertCount];
	memset( sum, 0, vertCount * sizeof( sum[0] ) );
	addendCount = new int[vertCount];
	memset( addendCount, 0, vertCount * sizeof( addendCount[0] ) );

	pt = (float *)VertAtIndex( baseVert, originalVertCount, vertStride );
	for ( curVertIndex = originalVertCount; curVertIndex < vertCount; curVertIndex++ )
	{
		mappedVertIndex = indexMap[curVertIndex];
		Vec3Add( pt, sum[mappedVertIndex], sum[mappedVertIndex] );
		addendCount[mappedVertIndex]++;
		pt = (float *)NextVert( pt, vertStride );
	}
	pt = (float *)VertAtIndex( baseVert, originalVertCount, vertStride );
	for ( curVertIndex = originalVertCount; curVertIndex < vertCount; curVertIndex++ )
	{
		assert( indexMap[curVertIndex] <= curVertIndex );
		if ( indexMap[curVertIndex] == curVertIndex )
		{
			assert( addendCount[curVertIndex] );
			Vec3Scale( sum[curVertIndex], 1.0f / addendCount[curVertIndex], sum[curVertIndex] );
			sum[curVertIndex][0] = FastRound( sum[curVertIndex][0] * 1024.0f ) * (1.0f / 1024.0f);
			sum[curVertIndex][1] = FastRound( sum[curVertIndex][1] * 1024.0f ) * (1.0f / 1024.0f);
			sum[curVertIndex][2] = FastRound( sum[curVertIndex][2] * 1024.0f ) * (1.0f / 1024.0f);
		}
		Vec3Copy( sum[indexMap[curVertIndex]], pt );
		pt = (float *)NextVert( pt, vertStride );
	}

	delete[] addendCount;
	delete[] sum;
}

static int FindLoopLength( int start, int ptCount, const int *indices )
{
	int		length;
	int		maxLength;

	assert( indices[start] != indices[(start + 1) % ptCount] );
	maxLength = ptCount / 2;
	for ( length = 2; length <= maxLength; length++ )
	{
		if ( indices[start] == indices[(start + length) % ptCount] )
			return length;
	}
	return 1;
}

static void FinishWindingLoops( int ptCount, const int *indices )
{
}

static int FindWindingLoops( int ptCount, const int *indices, int *loopStart, int *loopLength, int loopLimit )
{
	int		start;
	int		length;
	int		loopCount;

	assert( ptCount >= 3 );
	assert( indices );
	assert( loopStart );
	assert( loopLength );
	assertWithInt( loopLimit > 0, loopLimit );

	loopCount = 0;

	for ( start = 0; start < ptCount; start++ )
	{
		length = FindLoopLength( start, ptCount, indices );
		sanityCheckRange( length, 1, ptCount - 1 );
		if ( length > 1 )
		{
			if ( loopCount == loopLimit )
			{
				FinishWindingLoops( ptCount, indices );
				Error( "More than %i loops in a winding", loopLimit );
			}
			loopStart[loopCount] = start;
			loopLength[loopCount] = length;
			loopCount++;
		}
	}
	return loopCount;
}

static int RemoveRepeatedLoop( int ptCount, int *indices, const int *loopStart, const int *loopLength, int loopCount )
{
	int loop[2];
	int start;
	int length;

	for ( loop[0] = 0; loop[0] < loopCount; loop[0]++ )
	{
		start = loopStart[loop[0]];
		length = loopLength[loop[0]];
		for ( loop[1] = loop[0] + 1; loop[1] < loopCount; )
		{
			if ( loopLength[loop[0]] != loopLength[loop[1]] || indices[loopStart[loop[0]]] != indices[loopStart[loop[1]]] )
			{
				loop[1]++;
				continue;
			}
			if ( LoopsMatch( ptCount, indices, start, loopStart[loop[1]], loopLength[loop[0]] ) )
			{
				if ( start + length > ptCount )
					start = loopStart[loop[1]];
				ptCount -= length;
				memmove( &indices[start], &indices[start + length], (ptCount - start) * sizeof( indices[0] ) );
				return ptCount;
			}
			loop[1]++;
		}
	}
	return ptCount;
}

static bool LoopsMatch( int ptCount, const int *indices, int start0, int start1, int length )
{
	int		offset;

	if ( indices[start0] != indices[start1] )
		return false;
	for ( offset = 1; offset < length; offset++ )
	{
		if ( indices[(start0 + offset) % ptCount] != indices[(start1 + offset) % ptCount] )
			return false;
	}
	return true;
}

static int RemoveRepeatedLoops( int ptCount, int *indices )
{
	int		loopStart[MAX_WINDING_LOOPS];
	int		loopLength[MAX_WINDING_LOOPS];
	int		loopCount;
	int		newPtCount;

	if ( ptCount < 6 )
		return ptCount;
	for ( ;; )
	{
		loopCount = FindWindingLoops( ptCount, indices, loopStart, loopLength, MAX_WINDING_LOOPS );
		if ( loopCount <= 1 )
			return ptCount;
		newPtCount = RemoveRepeatedLoop( ptCount, indices, loopStart, loopLength, loopCount );
		if ( newPtCount == ptCount )
			return ptCount;
		ptCount = newPtCount;
	}
}

int SnapWindingToMergedVerts( int firstVertIndex, int pointCount, const int *vertRemap, int *snappedWinding )
{
	int pointNum;
	int snappedCount;
	while ( pointCount && vertRemap[firstVertIndex] == vertRemap[firstVertIndex + pointCount - 1] )
		pointCount--;
	snappedWinding[0] = vertRemap[firstVertIndex];
	snappedCount = 0;
	for ( pointNum = 1; pointNum < pointCount; pointNum++ )
	{
		if ( vertRemap[firstVertIndex + pointNum] != snappedWinding[snappedCount] )
		{
			snappedCount++;
			snappedWinding[snappedCount] = vertRemap[firstVertIndex + pointNum];
		}
	}
	pointCount = snappedCount + 1;
	pointCount = RemoveWindingSpikes( pointCount, snappedWinding );
	pointCount = RemoveRepeatedLoops( pointCount, snappedWinding );
	return pointCount;
}
