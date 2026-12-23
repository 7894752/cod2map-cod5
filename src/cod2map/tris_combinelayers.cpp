/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#include "qbsp.h"
#include "tris.h"
#include "tris_layered.h"
#include "../src/universal/com_color.h"

#define MAX_TRI_DESC_GROUPS 19584
#define MAX_TRI_DESC_PAIRS 2048
#define MAX_COMBINE_GROUP_TRIS 64

struct TriDescGroup
{
	int firstTriIndex;
	int triCount;
};

struct TriDescPair
{
	short triDescIndex[2];
	bool isActive;
};

static const TriDescGroup *s_sortTriDescGroups;

__inline void Byte4CopyVertexColorToRgba( const byte from[4], byte to[4] )
{
	Byte4SetRgba( to, from[2], from[1], from[0], from[3] );
}

static int __cdecl CompareTriDescPairs( const void *elem0, const void *elem1 )
{
	const TriDescPair *pair0 = (const TriDescPair *)elem0;
	const TriDescPair *pair1 = (const TriDescPair *)elem1;
	int i;
	int count0 = 0;
	int count1 = 0;

	for ( i = 0; i < 2; i++ )
	{
		count0 += s_sortTriDescGroups[pair0->triDescIndex[i]].triCount;
		count1 += s_sortTriDescGroups[pair1->triDescIndex[i]].triCount;
	}
	return count0 - count1;
}

static bool CanCombineTriDescriptors( const triRecord_t *a, const triRecord_t *b )
{
	const LayeredMaterialDesc *smallerDesc, *largeDesc;
	int layerIndex;
	int offset;
	if ( a->reflectionProbeIndex != b->reflectionProbeIndex ) return false;
	if ( a->primaryLightIndex != b->primaryLightIndex ) return false;
	if ( a->lmapIndex != b->lmapIndex ) return false;
	if ( a->lyrMtlDesc->layerCount > b->lyrMtlDesc->layerCount ) {
		smallerDesc = b->lyrMtlDesc;
		largeDesc = a->lyrMtlDesc;
	} else {
		smallerDesc = a->lyrMtlDesc;
		largeDesc = b->lyrMtlDesc;
	}
	if ( smallerDesc->layerCount != largeDesc->layerCount - 1 ) return false;
	if ( smallerDesc->normalMapCount != largeDesc->normalMapCount ) return false;
	if ( smallerDesc->mtlRaw[0] != largeDesc->mtlRaw[0] ) return false;
	offset = 0;
	for ( layerIndex = 1; layerIndex < smallerDesc->layerCount; layerIndex++ ) {
		if ( smallerDesc->mtlRaw[layerIndex] == largeDesc->mtlRaw[layerIndex + offset] ) continue;
		if ( offset ) return false;
		offset = 1;
		if ( smallerDesc->mtlRaw[layerIndex] != largeDesc->mtlRaw[layerIndex + offset] ) return false;
	}
	return true;
}

static int BuildTriDescPairs( triRecord_t *tris, const TriDescGroup *triDescGroups, int triDescCount, TriDescPair *pairs, int maxPairs )
{
	int pairCount = 0;
	int i, j;
	const triRecord_t *tri0, *tri1;
	for ( i = 1; i < triDescCount; i++ ) {
		tri0 = &tris[triDescGroups[i].firstTriIndex];
		for ( j = 0; j < i && triDescGroups[j].triCount < MAX_COMBINE_GROUP_TRIS; j++ ) {
			tri1 = &tris[triDescGroups[j].firstTriIndex];
			if ( !CanCombineTriDescriptors( tri0, tri1 ) ) continue;
			if ( tri0->lyrMtlDesc->layerCount < tri1->lyrMtlDesc->layerCount ) {
				pairs[pairCount].triDescIndex[0] = i;
				pairs[pairCount].triDescIndex[1] = j;
			} else {
				pairs[pairCount].triDescIndex[0] = j;
				pairs[pairCount].triDescIndex[1] = i;
			}
			pairs[pairCount].isActive = true;
			pairCount++;
			if ( pairCount == maxPairs ) return pairCount;
		}
	}
	return pairCount;
}

static int CountTriGroup( const triRecord_t *tris, int firstTri, int triCount )
{
	int id = tris[firstTri].triGroupId;
	int count = 1;
	while ( count < triCount && tris[firstTri + count].triGroupId == id ) count++;
	return count;
}

static void ExpandTriLayers( triVert_t *verts, triRecord_t *tris, int triCount, LayeredMaterialDesc *dstLyrMtlDesc )
{
	int layerNum;
	int weightIndexStart, weightIndexStop;
	int bytes;
	int triIndex, vi;
	triVert_t *vert;
	byte weightsArray[4];
	int weightIndex;
	assert( dstLyrMtlDesc->layerCount == tris[0].lyrMtlDesc->layerCount + 1 );
	assert( dstLyrMtlDesc->normalMapCount == tris[0].lyrMtlDesc->normalMapCount );
	assert( dstLyrMtlDesc->mtlRaw[0] == tris[0].lyrMtlDesc->mtlRaw[0] );
	layerNum = 1;
	while ( layerNum < tris[0].lyrMtlDesc->layerCount && dstLyrMtlDesc->mtlRaw[layerNum] == tris[0].lyrMtlDesc->mtlRaw[layerNum] ) {
		layerNum++;
	}
	weightIndexStart = dstLyrMtlDesc->layerCount - 1;
	weightIndexStop = layerNum;
	if ( dstLyrMtlDesc->layerCount > 4 ) {
		weightIndexStart -= dstLyrMtlDesc->layerCount - 4;
		weightIndexStop -= dstLyrMtlDesc->layerCount - 4;
	}
	assert( weightIndexStart >= weightIndexStop );
	bytes = sizeof( vec2_t ) * (dstLyrMtlDesc->layerCount - layerNum - 1);
	for ( triIndex = 0; triIndex < triCount; triIndex++ ) {
		for ( vi = 0; vi < 3; vi++ ) {
			vert = &verts[tris[triIndex].vertIndex[vi]];
			memmove( &vert->st[layerNum + 1], &vert->st[layerNum], bytes );
			Vec2Clear( vert->st[layerNum] );
			if ( dstLyrMtlDesc->layerCount == 2 ) {
				Byte4SetBgra( vert->color, vert->color[3], 0, 255, 255 );
			} else {
				Byte4CopyVertexColorToRgba( vert->color, weightsArray );
				for ( weightIndex = weightIndexStart; weightIndex != weightIndexStop; weightIndex-- ) weightsArray[weightIndex] = weightsArray[weightIndex - 1];
				weightsArray[weightIndex] = 0;
				Byte4CopyRgbaToVertexColor( weightsArray, vert->color );
			}
		}
		tris[triIndex].lyrMtlDesc = dstLyrMtlDesc;
	}
}

static void MoveTriRange( triRecord_t *tris, int sourceIndex, int destIndex, int triCount )
{
	triRecord_t temp[1024];
	int count;
	do {
		count = I_min( triCount, ARRAY_COUNT( temp ) );
		memcpy( temp, &tris[sourceIndex], count * sizeof( triRecord_t ) );
		if ( sourceIndex < destIndex ) {
			memmove( &tris[sourceIndex], &tris[sourceIndex + count], (destIndex - (sourceIndex + count)) * sizeof( triRecord_t ) );
			memcpy( &tris[destIndex - count], temp, count * sizeof( triRecord_t ) );
		} else {
			memmove( &tris[destIndex + count], &tris[destIndex], (sourceIndex - destIndex) * sizeof( triRecord_t ) );
			memcpy( &tris[destIndex], temp, count * sizeof( triRecord_t ) );
			sourceIndex += count;
			destIndex += count;
		}
		triCount -= count;
	} while ( triCount );
}

static void RemoveTriDescGroup( TriDescGroup *triDescGroups, TriDescPair *pairs, int removedIndex, int *pairCount, int *triDescCount )
{
	int i, j, num;
	--*triDescCount;
	for ( i = removedIndex; i < *triDescCount; i++ ) triDescGroups[i] = triDescGroups[i + 1];
	num = 0;
	for ( j = 0; j < *pairCount; j++ ) {
		if ( pairs[j].triDescIndex[0] == removedIndex ) continue;
		if ( pairs[j].triDescIndex[1] == removedIndex ) continue;
		pairs[num].triDescIndex[0] = pairs[j].triDescIndex[0];
		if ( pairs[num].triDescIndex[0] > removedIndex ) pairs[num].triDescIndex[0]--;
		pairs[num].triDescIndex[1] = pairs[j].triDescIndex[1];
		if ( pairs[num].triDescIndex[1] > removedIndex ) pairs[num].triDescIndex[1]--;
		num++;
	}
	*pairCount = num;
}

static bool MergeTriDescPair( triVert_t *verts, triRecord_t *tris, TriDescGroup *triDescGroups, TriDescPair *pairs, int pairIndex, int *pairCount, int *triDescCount )
{
	TriDescPair *activePair = &pairs[pairIndex];
	int triIndex[2];
	int triCount[2];
	LayeredMaterialDesc *dstLyrMtlDesc;
	bool merged;
	int totalShift;
	int groupId[2];
	int groupTriNum[2];
	int index, idx, firstShift, lastShift;
	triIndex[0] = triDescGroups[activePair->triDescIndex[0]].firstTriIndex;
	triIndex[1] = triDescGroups[activePair->triDescIndex[1]].firstTriIndex;
	triCount[0] = triDescGroups[activePair->triDescIndex[0]].triCount;
	triCount[1] = triDescGroups[activePair->triDescIndex[1]].triCount;
	dstLyrMtlDesc = tris[triIndex[1]].lyrMtlDesc;
	assertMsg( tris[triIndex[0]].lyrMtlDesc->layerCount + 1 == dstLyrMtlDesc->layerCount, "%i, %i", tris[triIndex[0]].lyrMtlDesc->layerCount + 1, dstLyrMtlDesc->layerCount );
	merged = false;
	totalShift = 0;
	do {
		groupId[0] = tris[triIndex[0]].triGroupId;
		groupId[1] = tris[triIndex[1]].triGroupId;
		if ( groupId[0] < groupId[1] ) {
			groupTriNum[0] = CountTriGroup( tris, triIndex[0], triCount[0] );
			triIndex[0] += groupTriNum[0];
			triCount[0] -= groupTriNum[0];
		} else if ( groupId[0] > groupId[1] ) {
			groupTriNum[1] = CountTriGroup( tris, triIndex[1], triCount[1] );
			triIndex[1] += groupTriNum[1];
			triCount[1] -= groupTriNum[1];
		} else {
			merged = true;
			groupTriNum[0] = CountTriGroup( tris, triIndex[0], triCount[0] );
			groupTriNum[1] = CountTriGroup( tris, triIndex[1], triCount[1] );
			ExpandTriLayers( verts, &tris[triIndex[0]], groupTriNum[0], dstLyrMtlDesc );
			MoveTriRange( tris, triIndex[0], triIndex[1] + groupTriNum[1], groupTriNum[0] );
			triDescGroups[activePair->triDescIndex[0]].triCount -= groupTriNum[0];
			triDescGroups[activePair->triDescIndex[1]].triCount += groupTriNum[0];
			if ( triIndex[0] < triIndex[1] ) {
				sanityCheckWithInt( totalShift <= 0, totalShift );
				totalShift -= groupTriNum[0];
				triIndex[1] += groupTriNum[1];
			} else {
				sanityCheckWithInt( totalShift >= 0, totalShift );
				totalShift += groupTriNum[0];
				triIndex[0] += groupTriNum[0];
				triIndex[1] += groupTriNum[0] + groupTriNum[1];
			}
			triCount[0] -= groupTriNum[0];
			triCount[1] -= groupTriNum[1];
		}
	} while ( triCount[0] && triCount[1] );
	if ( !merged ) return false;
	for ( index = 0; index < *pairCount; index++ ) {
		if ( pairs[index].triDescIndex[0] == activePair->triDescIndex[1] || pairs[index].triDescIndex[1] == activePair->triDescIndex[1] ) pairs[index].isActive = true;
	}
	if ( totalShift < 0 ) {
		assertMsg( activePair->triDescIndex[0] < activePair->triDescIndex[1], "%i, %i", activePair->triDescIndex[0], activePair->triDescIndex[1] );
		firstShift = activePair->triDescIndex[0] + 1;
		lastShift = activePair->triDescIndex[1];
	} else {
		assertMsg( activePair->triDescIndex[0] > activePair->triDescIndex[1], "%i, %i", activePair->triDescIndex[0], activePair->triDescIndex[1] );
		firstShift = activePair->triDescIndex[1] + 1;
		lastShift = activePair->triDescIndex[0];
	}
	for ( idx = firstShift; idx <= lastShift; idx++ ) triDescGroups[idx].firstTriIndex += totalShift;
	sanityCheckMsg( triIndex[0] + triCount[0] == triDescGroups[activePair->triDescIndex[0]].firstTriIndex + triDescGroups[activePair->triDescIndex[0]].triCount, "%i, %i", triIndex[0] + triCount[0], triDescGroups[activePair->triDescIndex[0]].firstTriIndex + triDescGroups[activePair->triDescIndex[0]].triCount );
	sanityCheckMsg( triIndex[1] + triCount[1] == triDescGroups[activePair->triDescIndex[1]].firstTriIndex + triDescGroups[activePair->triDescIndex[1]].triCount, "%i, %i", triIndex[1] + triCount[1], triDescGroups[activePair->triDescIndex[1]].firstTriIndex + triDescGroups[activePair->triDescIndex[1]].triCount );
	if ( !triDescGroups[activePair->triDescIndex[0]].triCount ) RemoveTriDescGroup( triDescGroups, pairs, activePair->triDescIndex[0], pairCount, triDescCount );
	return true;
}

static bool SameTriDescriptor( const triRecord_t *a, const triRecord_t *b )
{
	if ( a->lyrMtlDesc != b->lyrMtlDesc ) return false;
	if ( a->lmapIndex != b->lmapIndex ) return false;
	if ( a->reflectionProbeIndex != b->reflectionProbeIndex ) return false;
	if ( a->primaryLightIndex != b->primaryLightIndex ) return false;
	return true;
}

void MergeLayeredTriRecords( triRecord_t *tris, int triCount, triVert_t *verts, const int *indexMap )
{
	TriDescGroup triDescGroups[MAX_TRI_DESC_GROUPS];
	TriDescPair pairs[MAX_TRI_DESC_PAIRS];
	int triDescCount = 0;
	int firstTri, nextTri, pairCount, pairIndex;
	triRecord_t *triangleLists[2];
	int triSizes[2];
	for ( firstTri = 0; firstTri < triCount; firstTri = nextTri ) {
		nextTri = firstTri + 1;
		while ( nextTri < triCount && SameTriDescriptor( &tris[firstTri], &tris[nextTri] ) ) {
			nextTri++;
		}
		if ( triDescCount == MAX_TRI_DESC_GROUPS ) Error( "Too many material / reflection probe pairs when optimizing layered materials\n" );
		triDescGroups[triDescCount].firstTriIndex = firstTri;
		triDescGroups[triDescCount].triCount = nextTri - firstTri;
		triDescCount++;
	}
	if ( triDescCount == 1 ) return;
	pairCount = BuildTriDescPairs( tris, triDescGroups, triDescCount, pairs, MAX_TRI_DESC_PAIRS );
restart:
	if ( !pairCount ) return;
	s_sortTriDescGroups = triDescGroups;
	qsort( pairs, pairCount, sizeof( TriDescPair ), CompareTriDescPairs );
	s_sortTriDescGroups = NULL;
	for ( pairIndex = 0; pairIndex < pairCount; pairIndex++ ) {
		if ( !pairs[pairIndex].isActive ) continue;
		triangleLists[0] = &tris[triDescGroups[pairs[pairIndex].triDescIndex[0]].firstTriIndex];
		triangleLists[1] = &tris[triDescGroups[pairs[pairIndex].triDescIndex[1]].firstTriIndex];
		triSizes[0] = triDescGroups[pairs[pairIndex].triDescIndex[0]].triCount;
		triSizes[1] = triDescGroups[pairs[pairIndex].triDescIndex[1]].triCount;
		LabelAdjacentTris( triangleLists, triSizes, 2, indexMap );
		if ( !MergeTriDescPair( verts, tris, triDescGroups, pairs, pairIndex, &pairCount, &triDescCount ) ) continue;
		goto restart;
	}
}
