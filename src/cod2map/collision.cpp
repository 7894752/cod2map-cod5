/*
===========================================================================
cod2map (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/

#include "../common/cmdlib.h"
#include "../common/mathlib.h"
#include "../src/universal/com_math.h"
#include "qbsp.h"
#include "collision_decompose.h"
#include "../common/q_shared.h"
#include "../src/universal/assertive.h"

#include <limits.h>
#include <crtdbg.h>

// Reconstruction (not original source).
typedef std::vector<collisionTri_t>::iterator CollisionTriIter;

static int collNodeLimit = 8;
static float s_collVertWeldDistSq = 0.0001f;

#define	MAX_COLLISION_TRIS			MAX_MAP_COLLISIONTRIS
#define	MAX_COLLISION_VERTS			MAX_MAP_COLLISIONVERTS
#define	MAX_COLLISION_EDGES			( 3 * MAX_COLLISION_TRIS )
#define	MAX_COLLISION_PARTITIONS	0x20000
#define	COLLISION_EDGE_HASH_SIZE	1024

struct CollisionVert
{
	int partitionId;
	vec3_t xyz;
};

struct CollisionEdge
{
	int useCount;
	qboolean isWalkable;
	int isInterior;
	int isBorder;
	int contents;
	float normalZ;
	int vertIndex[2];
	int oppositeVert;
	CollisionEdge *hashNext;
};

static struct
{
	bool			initialized;
	int				firstTri;
	int				maxTris;
	int				triCount;
	collisionTri_t	*tris;
	int				firstVert;
	int				maxVerts;
	int				vertCount;
	CollisionVert	*verts;
	int				firstEdge;
	int				maxEdges;
	int				edgeCount;
	int				interiorEdgeCount;
	CollisionEdge	*edges;
	CollisionEdge	*edgeHash[COLLISION_EDGE_HASH_SIZE];
	int				firstPartition;
	int				maxPartitions;
	int				partitionCount;
	collisionPartition_t	*partitions;
	int				minPartitionTris;
	vec3_t			maxPartitionSize;
	float			maxPartitionSplitRatio;
	int unused;
} collGlob;

struct
{
	int duplicateTriCount;
	int hashRejectCount;
	int contentsRejectCount;
	int vertsRejectCount;
	int startTri;
} g_duplicateSearch;

Timer g_validationTimer;
Timer g_hullTimer;
Timer g_intersectTriTimer;
Timer g_hullNormalTimer;
Timer g_welderTimer;

static double s_meshBuildTime;
static double s_clusterTime;
static double s_writeTrisTime;

void CollVec_ComputeTrianglePlanes( const float *p0, const float *p1, const float *p2, const float *normal, float *plane1, float *plane2 );

static void TriArrayBounds( const collisionTri_t *triArray, int triCount, vec3_t mins, vec3_t maxs );

static void BeginCollision( void )
{
	if ( collGlob.initialized )
	{
		collGlob.firstTri = collGlob.triCount;
		collGlob.firstVert = collGlob.vertCount;
		collGlob.firstEdge = collGlob.edgeCount;
		collGlob.firstPartition = collGlob.partitionCount;
		return;
	}
	collGlob.initialized = true;
	collGlob.firstTri = 0;
	collGlob.maxTris = MAX_COLLISION_TRIS;
	collGlob.triCount = 0;
	collGlob.tris = new collisionTri_t[collGlob.maxTris];
	collGlob.firstVert = 0;
	collGlob.maxVerts = MAX_COLLISION_VERTS;
	collGlob.vertCount = 0;
	collGlob.verts = new CollisionVert[collGlob.maxVerts];
	collGlob.maxEdges = MAX_COLLISION_EDGES;
	collGlob.edgeCount = 0;
	collGlob.edges = new CollisionEdge[collGlob.maxEdges];
	memset( collGlob.edgeHash, 0, sizeof( collGlob.edgeHash ) );
	collGlob.firstPartition = 0;
	collGlob.maxPartitions = MAX_COLLISION_PARTITIONS;
	collGlob.partitionCount = 0;
	collGlob.partitions = new collisionPartition_t[collGlob.maxPartitions];
	collGlob.minPartitionTris = 5;
	Vec3Set( collGlob.maxPartitionSize, 64.0f, 64.0f, 64.0f );
	collGlob.maxPartitionSplitRatio = 0.5f;
}


static collisionTri_t *AllocCollisionTri( void )
{
	if ( collGlob.triCount == collGlob.maxTris )
		Error( "max curve/terrain collision triangles (%i) exceeded\n", collGlob.maxTris );
	collGlob.triCount++;
	return &collGlob.tris[collGlob.triCount - 1];
}

static int CollisionVertsMatch( const float *xyz0, const float *xyz1 )
{
	return Vec3DistanceSq( xyz0, xyz1 ) < s_collVertWeldDistSq;
}


static unsigned short AddCollisionVert( const vec3_t xyz )
{
	int vertIndex;
	CollisionVert *vert;

	vertIndex = collGlob.vertCount - collGlob.firstVert;
	vert = &collGlob.verts[collGlob.firstVert + vertIndex];
	while ( vertIndex-- )
	{
		--vert;
		if ( CollisionVertsMatch( xyz, vert->xyz ) )
			return collGlob.firstVert + vertIndex;
	}
	if ( collGlob.vertCount == collGlob.maxVerts )
		Error( "max curvenn/terrain collision vertices (%i) exceeded\n", collGlob.maxVerts );
	vertIndex = collGlob.vertCount++;
	vert = &collGlob.verts[vertIndex];
	vert->partitionId = 0;
	Vec3Copy( xyz, vert->xyz );
	return vertIndex;
}

static bool IsEdgeInterior( CollisionEdge *edge, int contents, const vec4_t plane )
{
	float	dist;
	float	distSq[2];

	if ( edge->contents != contents )
	{
		edge->contents = 0;
		edge->isBorder = qtrue;
		return false;
	}
	if ( edge->isBorder )
		return false;
	dist = Vec3Dot( plane, collGlob.verts[edge->oppositeVert].xyz ) - plane[3];
	if ( dist <= 0 )
		return false;
	distSq[0] = Vec3DistanceSq( collGlob.verts[edge->vertIndex[0]].xyz, collGlob.verts[edge->oppositeVert].xyz );
	distSq[1] = Vec3DistanceSq( collGlob.verts[edge->vertIndex[1]].xyz, collGlob.verts[edge->oppositeVert].xyz );
	if ( dist * dist < I_fmax( distSq[0], distSq[1] ) * 0.0000000064f )
		return false;
	return true;
}

static int CollisionEdgeHash( int vertIndex0, int vertIndex1 )
{
	return ( ( vertIndex0 + 31337 ) * ( vertIndex1 + 31337 ) ) & ( COLLISION_EDGE_HASH_SIZE - 1 );
}

static int AddCollisionEdge( int vertIndex0, int vertIndex1, int oppositeVert, int contents, const vec4_t plane )
{
	int				h;
	CollisionEdge	*edge;
	bool			reversed;
	bool			same;

	h = CollisionEdgeHash( vertIndex0, vertIndex1 );
	for ( edge = collGlob.edgeHash[h]; edge; edge = edge->hashNext )
	{
		reversed = vertIndex0 == edge->vertIndex[1] && vertIndex1 == edge->vertIndex[0];
		same = vertIndex0 == edge->vertIndex[0] && vertIndex1 == edge->vertIndex[1];
		if ( same || reversed )
		{
			edge->useCount++;
			if ( edge->useCount == 2 )
			{
				edge->isInterior = IsEdgeInterior( edge, contents, plane );
				if ( !edge->isInterior )
				{
					if ( !edge->isBorder && plane[2] * edge->normalZ <= 0 && plane[2] != edge->normalZ )
						edge->isBorder = qtrue;
					if ( edge->isBorder && edge->normalZ * edge->normalZ < plane[2] * plane[2] )
					{
						edge->oppositeVert = oppositeVert;
					}
				}
			}
			else
			{
				return -1;
			}
			if ( !edge->isWalkable && plane[2] >= 0.7f )
				edge->isWalkable = qtrue;
			return edge - collGlob.edges;
		}
	}

	if ( collGlob.edgeCount == collGlob.maxEdges )
		Error( "max curve/terrain collision edges (%i) exceeded\n", collGlob.maxEdges );
	edge = &collGlob.edges[collGlob.edgeCount++];
	edge->hashNext = collGlob.edgeHash[h];
	collGlob.edgeHash[h] = edge;
	edge->useCount = 1;
	edge->isWalkable = plane[2] >= 0.7f;
	edge->isBorder = qfalse;
	edge->isInterior = qfalse;
	edge->contents = contents;
	edge->normalZ = plane[2];
	edge->vertIndex[0] = vertIndex0;
	edge->vertIndex[1] = vertIndex1;
	edge->oppositeVert = oppositeVert;

	return edge - collGlob.edges;
}

static unsigned int CollisionTriHash( const unsigned short *vertIndices )
{
	int minIndex;
	int maxIndex;
	minIndex = I_min( I_min( vertIndices[0], vertIndices[1] ), vertIndices[2] );
	maxIndex = I_max( I_max( vertIndices[0], vertIndices[1] ), vertIndices[2] );
	return vertIndices[0] + vertIndices[1] + vertIndices[2] + ( minIndex << 8 ) + ( maxIndex << 16 );
}

static bool CollisionTriIndicesEqual( const unsigned short *a, const unsigned short *b )
{
	if ( a[0] == b[0] )
		return a[1] == b[1] && a[2] == b[2];
	if ( a[1] == b[1] )
		return a[2] == b[2] && a[0] == b[0];
	if ( a[2] == b[2] )
		return a[0] == b[0] && a[1] == b[1];
	return false;
}

static bool FindDuplicateCollisionTri( unsigned int hash, const unsigned short *vertIndices, unsigned char alpha, mapDrawSurface_t *ds )
{
	int triIndex;
	int remaining;
	collisionTri_t *tri;

	remaining = collGlob.triCount;
	g_duplicateSearch.startTri -= 5;
	triIndex = I_clamp( g_duplicateSearch.startTri, 0, collGlob.triCount - 1 );
	g_duplicateSearch.startTri = triIndex;
	while ( remaining )
	{
		tri = &collGlob.tris[triIndex];
		triIndex++;
		remaining--;
		if ( triIndex >= collGlob.triCount )
			triIndex = 0;
		if ( tri->hash != hash )
		{
			g_duplicateSearch.hashRejectCount++;
			continue;
		}
		if ( tri->ds->contents != ds->contents )
		{
			g_duplicateSearch.contentsRejectCount++;
			continue;
		}
		if ( !CollisionTriIndicesEqual( tri->vertIndices, vertIndices ) )
		{
			g_duplicateSearch.vertsRejectCount++;
			continue;
		}
		g_duplicateSearch.duplicateTriCount++;
		if ( MaterialHasHigherPriority( ds->mtlTex, tri->ds->mtlTex ) )
		{
			if ( tri->alpha < 128 )
			{
				tri->ds = ds;
				tri->alpha = alpha;
			}
		}
		else if ( alpha >= 128 )
		{
			tri->ds = ds;
			tri->alpha = alpha;
		}
		g_duplicateSearch.startTri = triIndex;
		return true;
	}
	return false;
}

static void AddCollisionTri( const vec3_t v0, const vec3_t v1, const vec3_t v2, unsigned char alpha, mapDrawSurface_t *ds )
{
	vec4_t			plane;
	collisionTri_t	*tri;
	int oldVertCount;
	unsigned short vertIndices[3];
	int edge0, edge1, edge2;
	unsigned int hash;

	if ( !PlaneFromPoints( plane, v0, v1, v2 ) )
		return;
	oldVertCount = collGlob.vertCount;
	vertIndices[0] = AddCollisionVert( v0 );
	vertIndices[1] = AddCollisionVert( v1 );
	vertIndices[2] = AddCollisionVert( v2 );
	if ( vertIndices[0] == vertIndices[1] || vertIndices[1] == vertIndices[2] || vertIndices[0] == vertIndices[2] )
		return;
	hash = CollisionTriHash( vertIndices );
	if ( oldVertCount == collGlob.vertCount && FindDuplicateCollisionTri( hash, vertIndices, alpha, ds ) )
		return;
	edge0 = AddCollisionEdge( vertIndices[1], vertIndices[2], vertIndices[0], ds->contents, plane );
	if ( edge0 == -1 )
		return;
	edge1 = AddCollisionEdge( vertIndices[2], vertIndices[0], vertIndices[1], ds->contents, plane );
	if ( edge1 == -1 )
		return;
	edge2 = AddCollisionEdge( vertIndices[0], vertIndices[1], vertIndices[2], ds->contents, plane );
	if ( edge2 == -1 )
		return;
	tri = AllocCollisionTri();
	Vec3Copy( v0, tri->mins );
	Vec3Copy( v0, tri->maxs );
	AddPointToBounds( v1, tri->mins, tri->maxs );
	AddPointToBounds( v2, tri->mins, tri->maxs );
	tri->ds = ds;
	tri->partitionId = 0;
	Vec4Copy( plane, tri->plane );
	CollVec_ComputeTrianglePlanes( v0, v1, v2, plane, tri->svec, tri->tvec );
	tri->alpha = alpha;
	tri->hash = hash;
	tri->vertIndices[0] = vertIndices[0];
	tri->vertIndices[1] = vertIndices[1];
	tri->vertIndices[2] = vertIndices[2];
	tri->edgeIndices[0] = edge0;
	tri->edgeIndices[1] = edge1;
	tri->edgeIndices[2] = edge2;
}

static void AddPatchCollision( mapDrawSurface_t *ds )
{
	mesh_t	in;
	mesh_t	*subdivided;
	mesh_t	*mesh;
	int		x, y;
	int		i00, i10, i01, i11;

	in.width = ds->u.patch.width;
	in.height = ds->u.patch.height;
	in.verts = ds->verts;
	subdivided = SubdivideMesh( in, (float)ds->u.patch.subdivisions, 999.0f, NULL, NULL );
	PutMeshOnCurve( *subdivided );
	mesh = RemoveLinearMeshColumnsRows( subdivided, NULL, NULL );
	FreeMesh( subdivided );
	for ( x = 0; x < mesh->width - 1; x++ )
	{
		for ( y = 0; y < mesh->height - 1; y++ )
		{
			i00 = x + y * mesh->width;
			i10 = i00 + 1;
			i01 = i00 + mesh->width;
			i11 = i01 + 1;
			AddCollisionTri( mesh->verts[i01].xyz, mesh->verts[i11].xyz, mesh->verts[i10].xyz, 255, ds );
			AddCollisionTri( mesh->verts[i10].xyz, mesh->verts[i00].xyz, mesh->verts[i01].xyz, 255, ds );
		}
	}
	FreeMesh( mesh );
}

static void AddTriangleSoupCollision( mapDrawSurface_t *ds )
{
	int idx;
	int i0, i1, i2;
	unsigned char alpha;
	for ( idx = 0; idx < ds->u.triSoup.indexCount; idx += 3 )
	{
		i0 = ds->u.triSoup.indexes[idx];
		i1 = ds->u.triSoup.indexes[idx + 1];
		i2 = ds->u.triSoup.indexes[idx + 2];
		if ( ( ds->mtlTex->info.toolFlags & 0x70 ) == 0x10 )
			alpha = 255;
		else
		{
			alpha = ( ds->verts[i0].color[3] + ds->verts[i1].color[3] + ds->verts[i2].color[3] + 2 ) / 3;
			if ( !alpha )
				continue;
		}
		AddCollisionTri( ds->verts[i0].xyz, ds->verts[i1].xyz, ds->verts[i2].xyz, alpha, ds );
	}
}

static void AddCollisionSurfaces( entity_t *entity )
{
	int					i;
	mapDrawSurface_t	*desc;

	for ( i = entity->firstDrawSurf; i < numMapDrawSurfs; i++ )
	{
		desc = &mapDrawSurfs[i];
		if ( !desc->vertCount )
			continue;
		if ( !desc->contents )
			continue;
		if ( desc->contents & CONTENTS_NONCOLLIDING )
			continue;
		if ( desc->patch )
			AddPatchCollision( desc );
		else if ( desc->triangleSoup )
			AddTriangleSoupCollision( desc );
	}

}

static void AssignTriPartitionIds( void )
{
	int				triIndex;
	int				freeTri;
	int				partitionId;
	bool			grew;
	collisionTri_t	*tri;
	CollisionVert	*verts[3];

	freeTri = collGlob.firstTri;
	partitionId = collGlob.partitionCount + 1;
	for ( ;; )
	{
		tri = &collGlob.tris[freeTri];
		verts[0] = &collGlob.verts[tri->vertIndices[0]];
		verts[1] = &collGlob.verts[tri->vertIndices[1]];
		verts[2] = &collGlob.verts[tri->vertIndices[2]];
		sanityCheck( verts[0]->partitionId == 0 );
		sanityCheck( verts[1]->partitionId == 0 );
		sanityCheck( verts[2]->partitionId == 0 );

		verts[0]->partitionId = partitionId;
		verts[1]->partitionId = partitionId;
		verts[2]->partitionId = partitionId;

		do
		{
			grew = false;
			triIndex = freeTri;
			freeTri = -1;

			sanityCheck( collGlob.tris[triIndex].partitionId == 0 );
			tri = &collGlob.tris[triIndex];
			for ( ; triIndex < collGlob.triCount; triIndex++, tri++ )
			{
				if ( tri->partitionId )
					continue;
				verts[0] = &collGlob.verts[tri->vertIndices[0]];
				verts[1] = &collGlob.verts[tri->vertIndices[1]];
				verts[2] = &collGlob.verts[tri->vertIndices[2]];
				sanityCheck( verts[0]->partitionId == 0 || verts[0]->partitionId == partitionId );
				sanityCheck( verts[1]->partitionId == 0 || verts[1]->partitionId == partitionId );
				sanityCheck( verts[2]->partitionId == 0 || verts[2]->partitionId == partitionId );
				if ( verts[0]->partitionId || verts[1]->partitionId || verts[2]->partitionId )
				{
					if ( !verts[0]->partitionId )
					{
						verts[0]->partitionId = partitionId;
						grew = true;
					}
					if ( !verts[1]->partitionId )
					{
						verts[1]->partitionId = partitionId;
						grew = true;
					}
					if ( !verts[2]->partitionId )
					{
						verts[2]->partitionId = partitionId;
						grew = true;
					}
					tri->partitionId = partitionId;
				}
				else if ( freeTri < 0 )
				{
					freeTri = triIndex;
				}
			}
			if ( freeTri < 0 )
			{
				collGlob.partitionCount = partitionId;
				return;
			}
		}
		while ( grew );
		partitionId++;
	}
}

static int CompareTrisByMaterial( const void *e0, const void *e1 )
{
	const collisionTri_t	*tri0;
	const collisionTri_t	*tri1;
	int						diff;

	tri0 = (const collisionTri_t *)e0;
	tri1 = (const collisionTri_t *)e1;
	assert( tri0->ds );
	assert( tri1->ds );
	diff = tri0->ds->contents - tri1->ds->contents;
	if ( diff )
		return diff;

	assert( tri0->ds->mtlTex );
	assert( tri1->ds->mtlTex );
	diff = tri0->ds->mtlTex->info.surfaceFlags - tri1->ds->mtlTex->info.surfaceFlags;
	return diff;
}

static void SortTrisByMaterial( collisionTri_t *triArray, int triCount )
{
	int		triIndex;
	int		partitionId;
	int		groupSize;
	collisionTri_t *t;

	assert( triArray );
	assert( triCount );
	qsort( triArray, triCount, sizeof( collisionTri_t ), CompareTrisByMaterial );
	partitionId = triArray[0].partitionId;
	groupSize = 0;
	for ( triIndex = 0, t = triArray; triIndex < triCount - 1; triIndex++, t++ )
	{
		if ( t[0].ds->contents != t[1].ds->contents
			|| t[0].ds->mtlTex->info.surfaceFlags != t[1].ds->mtlTex->info.surfaceFlags )
		{
			partitionId = ++collGlob.partitionCount;
			groupSize = 0;
		}
		t[1].partitionId = partitionId;
		groupSize++;
	}
}

static void TriArrayBounds( const collisionTri_t *triArray, int triCount, vec3_t mins, vec3_t maxs )
{
	int		triIndex;

	Vec3Copy( triArray[0].mins, mins );
	Vec3Copy( triArray[0].maxs, maxs );
	for ( triIndex = 1; triIndex < triCount; triIndex++ )
		ExpandBounds( triArray[triIndex].mins, triArray[triIndex].maxs, mins, maxs );
}

static void FinishTriPartition( collisionTri_t *triArray, int triCount )
{
	collisionPartition_t	*partition;

	partition = &collGlob.partitions[triArray->partitionId - 1];
	partition->tris = triArray;
	partition->triCount = triCount;
	TriArrayBounds( triArray, triCount, partition->mins, partition->maxs );
	partition->index = partition - collGlob.partitions;
}

static void ForEachTriPartition( void (*callback)( collisionTri_t *triArray, int triCount ) )
{
	int				triIndex;
	int				nextTriIndex;
	collisionTri_t	*tri;

	for ( triIndex = collGlob.firstTri; triIndex < collGlob.triCount; triIndex = nextTriIndex )
	{
		tri = &collGlob.tris[triIndex];
		nextTriIndex = triIndex + 1;
		while ( nextTriIndex < collGlob.triCount && tri->partitionId == collGlob.tris[nextTriIndex].partitionId )
			nextTriIndex++;
		callback( tri, nextTriIndex - triIndex );
	}
}

static int CompareTrisByPartitionId( const void *e0, const void *e1 )
{
	return ((const collisionTri_t *)e0)->partitionId - ((const collisionTri_t *)e1)->partitionId;
}

static void SortTrisByPartitionId( void )
{
	collisionTri_t *tris;
	int triCount;
	tris = &collGlob.tris[collGlob.firstTri];
	triCount = collGlob.triCount - collGlob.firstTri;
	qsort( tris, triCount, sizeof( collisionTri_t ), CompareTrisByPartitionId );
}

static int FilterPartitionWindingIntoTree_r( winding_t *w, int partitionIndex, node_t *node )
{
	winding_t		*front, *back;
	plane_t			*plane;
	drawSurfRef_t	*ref;
	int				count;

	assert( w );
	if ( node->planenum != PLANENUM_LEAF )
	{
		plane = &mapplanes[node->planenum];
		ClipWindingEpsilon( w, plane->normal, plane->dist, ON_EPSILON, &front, &back, qtrue );
		assert( front != w );
		assert( back != w );
		FreeWinding( w );
		count = 0;
		if ( front )
			count += FilterPartitionWindingIntoTree_r( front, partitionIndex, node->children[0] );
		if ( back )
			count += FilterPartitionWindingIntoTree_r( back, partitionIndex, node->children[1] );
		return count;
	}

	FreeWinding( w );
	if ( node->opaque == 1 )
		return 0;
	for ( ref = node->collisionSurfReferences; ref; ref = ref->nextRef )
	{
		if ( ref->outputNumber == partitionIndex )
			return 0;
	}
	ref = new drawSurfRef_t;
	ref->outputNumber = partitionIndex;
	ref->nextRef = node->collisionSurfReferences;
	node->collisionSurfReferences = ref;
	return 1;
}

static void FilterPartitionsIntoTree( node_t *headnode )
{
	int						partitionIndex;
	collisionPartition_t	*partition;
	int						triIndex;
	collisionTri_t			*tri;
	winding_t				*w;

	for ( partitionIndex = collGlob.firstPartition; partitionIndex < collGlob.partitionCount; partitionIndex++ )
	{
		partition = &collGlob.partitions[partitionIndex];
		for ( triIndex = 0, tri = partition->tris; triIndex < partition->triCount; triIndex++, tri++ )
		{
			w = AllocWinding( 3 );
			w->ptCount = 3;
			Vec3Copy( collGlob.verts[tri->vertIndices[0]].xyz, w->pts[0] );
			Vec3Copy( collGlob.verts[tri->vertIndices[1]].xyz, w->pts[1] );
			Vec3Copy( collGlob.verts[tri->vertIndices[2]].xyz, w->pts[2] );
			FilterPartitionWindingIntoTree_r( w, partitionIndex, headnode );
		}
	}
}

static float CollideBoxListSplitPosition( collideBox_t *list, int listCount, int axis )
{
	float splitPos;
	int localCount;
	collideBox_t *aabb;
	assert( listCount > 0 );
	localCount = 0;
	splitPos = 0;
	aabb = list;
	while ( aabb )
	{
		splitPos += ( aabb->mins[axis] + aabb->maxs[axis] ) / 2.0;
		aabb = aabb->nextSibling;
		localCount++;
	}
	assert( localCount == listCount );
	return splitPos / listCount;
}

static int CollideBoxListSplitScore( collideBox_t *list, int listCount, int axis, float splitPos )
{
	int rightCount;
	collideBox_t *aabb;
	int leftCount;
	assert( listCount > 0 );
	leftCount = 0;
	rightCount = 0;
	aabb = list;
	while ( aabb )
	{
		if ( aabb->mins[axis] > splitPos ) rightCount++;
		else if ( aabb->maxs[axis] < splitPos ) leftCount++;
		aabb = aabb->nextSibling;
	}
	if ( rightCount < leftCount ) return rightCount;
	else return leftCount;
}

static int ScoreCollideBoxListSplit( collideBox_t *list, int listCount, int axis, float *splitPos )
{
	bcassert( axis, 3 );
	*splitPos = CollideBoxListSplitPosition( list, listCount, axis );
	return CollideBoxListSplitScore( list, listCount, axis, *splitPos );
}

static bool FindCollideBoxListSplit( collideBox_t *list, int listCount, int *splitAxis, float *splitPos )
{
	int score;
	int axis;
	float pt;
	int bestScore;
	if ( listCount < collNodeLimit ) return false;
	bestScore = INT_MIN;
	for ( axis = 0; axis < 3; axis++ )
	{
		score = ScoreCollideBoxListSplit( list, listCount, axis, &pt );
		if ( score > bestScore )
		{
			bestScore = score;
			*splitAxis = axis;
			*splitPos = pt;
		}
	}
	if ( bestScore <= 0 ) return false;
	bcassert( *splitAxis, 3 );
	return true;
}

static void PrependCollideBox( collideBox_t **aabbList, int *listCount, collideBox_t *aabb )
{
	assert( aabb );
	assert( !aabb->nextSibling );
	aabb->nextSibling = *aabbList;
	*aabbList = aabb;
	(*listCount)++;
}

static void SplitCollideBoxList( collideBox_t **list, int *listCount, collideBox_t **listRight, int *listCountRight, int axis, float splitPos )
{
	collideBox_t *listLeft;
	collideBox_t *next;
	collideBox_t *aabb;
	int listCountLeft;
	assert( listCount > 0 );
	listLeft = NULL;
	listCountLeft = 0;
	aabb = *list;
	while ( aabb )
	{
		assert( !aabb->firstChild );
		next = aabb->nextSibling;
		aabb->nextSibling = NULL;
		if ( ( aabb->mins[axis] + aabb->maxs[axis] ) / 2.0 < splitPos )
			PrependCollideBox( &listLeft, &listCountLeft, aabb );
		else
			PrependCollideBox( listRight, listCountRight, aabb );
		aabb = next;
	}
	assert( (*listCount) == listCountLeft + *listCountRight );
	*list = listLeft;
	*listCount = listCountLeft;
}

static void AppendCollideBoxList( collideBox_t *aabbList, collideBox_t *list )
{
	collideBox_t *aabb;
	assert( aabbList );
	aabb = aabbList;
	while ( aabb->nextSibling ) aabb = aabb->nextSibling;
	assert( !aabb->nextSibling );
	aabb->nextSibling = list;
}

static collideBox_t *GroupCollideBoxList( collideBox_t *list )
{
	collideBox_t *child;
	collideBox_t *box;
	box = new collideBox_t;
	box->partition = NULL;
	box->firstChild = list;
	box->nextSibling = NULL;
	ClearBounds( box->mins, box->maxs );
	for ( child = list; child; child = child->nextSibling )
		ExpandBounds( child->mins, child->maxs, box->mins, box->maxs );
	return box;
}

static collideBox_t *CollideBoxForList( collideBox_t *list, int listCount )
{
	int axis;
	float splitPt;
	collideBox_t *listRight;
	int rightCount;
	if ( listCount == 1 ) return list;
	if ( FindCollideBoxListSplit( list, listCount, &axis, &splitPt ) )
	{
		listRight = NULL;
		rightCount = 0;
		SplitCollideBoxList( &list, &listCount, &listRight, &rightCount, axis, splitPt );
		assert( listCount > 0 );
		assert( rightCount > 0 );
		list = CollideBoxForList( list, listCount );
		listRight = CollideBoxForList( listRight, rightCount );
		if ( listCount + rightCount < collNodeLimit )
		{
			AppendCollideBoxList( list, listRight );
			listCount += rightCount;
		}
		else
		{
			list = GroupCollideBoxList( list );
			listRight = GroupCollideBoxList( listRight );
			AppendCollideBoxList( list, listRight );
		}
	}
	return GroupCollideBoxList( list );
}

static int ComparePartitionMaterials( const collisionPartition_t *partition0, const collisionPartition_t *partition1 )
{
	int		diff;

	diff = partition0->tris->ds->contents - partition1->tris->ds->contents;
	if ( diff )
		return diff;
	diff = partition0->tris->ds->mtlTex->info.surfaceFlags - partition1->tris->ds->mtlTex->info.surfaceFlags;
	return diff;
}

static int ComparePartitionsByMaterial( const void *e0, const void *e1 )
{
	const collisionPartition_t	*partition0;
	const collisionPartition_t	*partition1;

	partition0 = *(const collisionPartition_t **)e0;
	partition1 = *(const collisionPartition_t **)e1;
	return ComparePartitionMaterials( partition0, partition1 );
}

static collideBox_t *AllocCollideBox( collisionPartition_t *partition, collideBox_t *next )
{
	collideBox_t	*box;

	box = new collideBox_t;
	Vec3Copy( partition->mins, box->mins );
	Vec3Copy( partition->maxs, box->maxs );
	box->partition = partition;
	box->firstChild = NULL;
	box->nextSibling = next;
	return box;
}

static void BuildLeafCollideBoxes( node_t *leaf )
{
	collisionPartition_t	*partitionArray[MAX_COLLISION_PARTITIONS];
	int						partitionCount;
	drawSurfRef_t			*ref;
	int						partitionIndexFirst;
	int						partitionIndex;
	collideBox_t			*boxGroup;
	collisionPartition_t	*firstPartition;
	collisionPartition_t	*otherPartition;

	assert( leaf->planenum == PLANENUM_LEAF );
	if ( !leaf->collisionSurfReferences )
		return;

	partitionCount = 0;
	for ( ref = leaf->collisionSurfReferences; ref; ref = ref->nextRef )
	{
		partitionArray[partitionCount++] = &collGlob.partitions[ref->outputNumber];
	}

	qsort( partitionArray, partitionCount, sizeof( partitionArray[0] ), ComparePartitionsByMaterial );

	for ( partitionIndexFirst = 0; partitionIndexFirst < partitionCount; partitionIndexFirst = partitionIndex )
	{
		firstPartition = partitionArray[partitionIndexFirst];
		boxGroup = AllocCollideBox( firstPartition, NULL );
		for ( partitionIndex = partitionIndexFirst + 1; partitionIndex < partitionCount; partitionIndex++ )
		{
			otherPartition = partitionArray[partitionIndex];
			if ( ComparePartitionMaterials( otherPartition, firstPartition ) )
			{
				break;
			}
			boxGroup = AllocCollideBox( otherPartition, boxGroup );
		}

		sanityCheck( leaf->collideBoxList == NULL || partitionIndexFirst != 0 );
		boxGroup = CollideBoxForList( boxGroup, partitionIndex - partitionIndexFirst );
		boxGroup->nextSibling = leaf->collideBoxList;
		leaf->collideBoxList = boxGroup;
	}
}

static void BuildCollideBoxes_r( node_t *node )
{
	assert( node );
	if ( node->planenum != PLANENUM_LEAF )
	{
		BuildCollideBoxes_r( node->children[0] );
		BuildCollideBoxes_r( node->children[1] );
	}
	else
	{
		BuildLeafCollideBoxes( node );
	}
}

static void EmitCollisionVerts( void )
{
	int vertIndex;
	CollisionVert *vert;
	vec3_t *out;
	for ( vertIndex = collGlob.firstVert; vertIndex < collGlob.vertCount; vertIndex++ )
	{
		vert = &collGlob.verts[vertIndex];
		if ( collisionVertCount == MAX_MAP_COLLISIONVERTS )
			Error( "MAX_MAP_COLLISIONVERTS (%i) exceeded", MAX_MAP_COLLISIONVERTS );
		out = &collisionVerts[collisionVertCount];
		Vec3Copy( vert->xyz, *out );
		collisionVertCount++;
	}
}

static void EmitCollisionEdgeWalkability( const CollisionEdge *edge, int triIndex, int edgeIndex )
{
	int index;
	if ( !edge->isWalkable )
		return;
	index = triIndex * 3 + edgeIndex;
	collisionTriEdgeIsWalkable[index >> 3] |= 1 << ( index & 7 );
}

static void EmitCollisionTris( collisionTri_t *tris, int triCount )
{
	int triIndex;
	unsigned short *dst;
	collisionTri_t *tri;
	for ( triIndex = 0, tri = tris; triIndex < triCount; triIndex++, tri++ )
	{
		if ( collisionTriCount == MAX_MAP_COLLISIONTRIS )
			Error( "MAX_MAP_COLLISIONTRIS (%i) exceeded", MAX_MAP_COLLISIONTRIS );
		dst = &collisionTris[3 * collisionTriCount];
		dst[0] = tri->vertIndices[0];
		dst[1] = tri->vertIndices[1];
		dst[2] = tri->vertIndices[2];
		EmitCollisionEdgeWalkability( &collGlob.edges[tri->edgeIndices[0]], collisionTriCount, 0 );
		EmitCollisionEdgeWalkability( &collGlob.edges[tri->edgeIndices[1]], collisionTriCount, 1 );
		EmitCollisionEdgeWalkability( &collGlob.edges[tri->edgeIndices[2]], collisionTriCount, 2 );
		collisionTriCount++;
	}
}

static unsigned char EmitCollisionBorders( collisionTri_t *tris, int triCount )
{
	int triIndex;
	int edgeIndex;
	collisionTri_t *tri;
	CollisionEdge *edge;
	dcollisionBorder_t *border;
	float length;
	const float *startVert;
	unsigned char borderCount;
	const float *v0;
	const float *v1;
	vec3_t edgeDir;
	borderCount = 0;
	for ( triIndex = 0, tri = tris; triIndex < triCount; triIndex++, tri++ )
	{
		for ( edgeIndex = 0; edgeIndex < 3; edgeIndex++ )
		{
			edge = &collGlob.edges[tri->edgeIndices[edgeIndex]];
			if ( edge->isInterior || !edge->isBorder )
				continue;
			if ( edge->contents )
				edge->isBorder = qfalse;
			if ( collisionBorderCount == MAX_MAP_COLLISIONBORDERS )
				Error( "MAX_MAP_COLLISIONBORDERS (%i) exceeded", MAX_MAP_COLLISIONBORDERS );
			border = &collisionBorders[collisionBorderCount];
			v0 = collGlob.verts[edge->vertIndex[0]].xyz;
			v1 = collGlob.verts[edge->vertIndex[1]].xyz;
			Vec3Sub( v1, v0, edgeDir );
			border->distEq[0] = -edgeDir[1];
			border->distEq[1] = edgeDir[0];
			length = Vec2Normalize( border->distEq );
			if ( length == 0 )
				continue;
			border->distEq[2] = Vec2Dot( border->distEq, v0 );
			if ( Vec2Dot( border->distEq, collGlob.verts[edge->oppositeVert].xyz ) - border->distEq[2] < 0 )
			{
				startVert = v0;
				border->zSlope = edgeDir[2] / length;
			}
			else
			{
				Vec3Negate( border->distEq, border->distEq );
				startVert = v1;
				border->zSlope = -edgeDir[2] / length;
			}
			border->zBase = startVert[2];
			border->start = border->distEq[1] * startVert[0] - border->distEq[0] * startVert[1];
			border->length = length;
			collisionBorderCount++;
			borderCount++;
		}
	}
	return borderCount;
}

static void EmitCollisionUinds( int firstIndex, int indexCount )
{
	int		indexIter;
	int		uindIter;
	int		fuind;

	fuind = numuinds;
	for ( indexIter = firstIndex; indexIter < firstIndex + indexCount; indexIter++ )
	{
		for ( uindIter = fuind; uindIter < numuinds; uindIter++ )
		{
			if ( collisionTris[indexIter] == duinds[uindIter] )
				break;
		}
		if ( uindIter != numuinds )
			continue;
		if ( numuinds >= MAX_MAP_COLLISIONINDS )
		{
			printf( "verts(%d) polies(%d) partitions(%d)", collGlob.vertCount, collGlob.triCount, collGlob.partitionCount );
			Error( "MAX_MAP_COLLISIONINDS (%i) exceeded", MAX_MAP_COLLISIONINDS );
		}
		duinds[numuinds] = collisionTris[indexIter];
		numuinds++;
	}
}

static void EmitCollisionPartitions( void )
{
	int						partitionIndex;
	collisionPartition_t	*partition;
	dcollisionPartition_t	*diskPartition;

	for ( partitionIndex = collGlob.firstPartition; partitionIndex < collGlob.partitionCount; partitionIndex++ )
	{
		if ( collisionPartCount == MAX_MAP_COLLISIONPARTITIONS )
			Error( "MAX_MAP_COLLISIONPARTITIONS (%i) exceeded", MAX_MAP_COLLISIONPARTITIONS );
		partition = &collGlob.partitions[partitionIndex];
		diskPartition = &collisionParts[collisionPartCount];
		diskPartition->checkStamp = 0;
		diskPartition->triCount = partition->triCount;
		assert( diskPartition->triCount == partition->triCount );
		diskPartition->firstTri = collisionTriCount;
		diskPartition->firstBorder = collisionBorderCount;
		EmitCollisionTris( partition->tris, partition->triCount );
		diskPartition->borderCount = EmitCollisionBorders( partition->tris, partition->triCount );
		diskPartition->fuind = numuinds;
		EmitCollisionUinds( 3 * diskPartition->firstTri, 3 * diskPartition->triCount );
		diskPartition->nuinds = numuinds - diskPartition->fuind;
		collisionPartCount++;
	}
}

static void EmitCollision( void )
{
	EmitCollisionVerts();
	EmitCollisionPartitions();
}

void ReadCollisionNodeLimit( entity_t *ent )
{
	const char *value;
	value = ValueForKey( ent, "coll_node_limit" );
	assert( value );
	if ( value[0] && value[0] != '0' ) collNodeLimit = atoi( value );
}

static void DecomposeTriPartition( collisionTri_t *triArray, int triCount )
{
	double						start, end;
	int							vertIndex, triIndex, clusterIndex, clusterTriIndex;
	int							outIndex, partitionId;

	start = I_FloatTime();

	std::vector<CollisionMesh> meshes;
	meshes.push_back( CollisionMesh() );
	CollisionMesh &mesh = meshes.back();
	mesh.m_key.contents = 0;
	mesh.m_key.surfaceFlags = 0;

	mesh.m_verts.resize( collGlob.vertCount );
	for ( vertIndex = 0; vertIndex < collGlob.vertCount; vertIndex++ )
	{
		mesh.m_verts[vertIndex] = Vec3( collGlob.verts[vertIndex].xyz );
	}

	std::vector<unsigned int> indices;
	indices.resize( 3 * triCount );
	for ( triIndex = 0; triIndex < triCount; triIndex++ )
	{
		const collisionTri_t &tri = triArray[triIndex];
		indices[3 * triIndex + 0] = tri.vertIndices[0];
		indices[3 * triIndex + 1] = tri.vertIndices[1];
		indices[3 * triIndex + 2] = tri.vertIndices[2];
	}

	mesh.Build( true, &indices );
	end = I_FloatTime();
	s_meshBuildTime += end - start;
	start = end;

	std::vector<ConvexCluster> clusters;
	Decompose( meshes, 0, clusters, "qhull QJ Pp", 16 );
	end = I_FloatTime();
	s_clusterTime += end - start;
	start = end;

	std::vector<collisionTri_t> tris;
	tris.resize( triCount );
	for ( triIndex = 0; triIndex < triCount; triIndex++ )
		tris[triIndex] = triArray[triIndex];

	outIndex = 0;
	partitionId = triArray->partitionId;
	const int clusterCount = clusters.size();
	for ( clusterIndex = 0; clusterIndex < clusterCount; clusterIndex++ )
	{
		ConvexCluster &cluster = clusters[clusterIndex];
		const int clusterTriCount = cluster.m_tris.size();
		for ( clusterTriIndex = 0; clusterTriIndex < clusterTriCount; clusterTriIndex++, outIndex++ )
		{
			const MeshTriangle *meshTri = cluster.m_tris[clusterTriIndex];
			const int sourceIndex = meshTri - &cluster.m_mesh.m_tris[0];
			triArray[outIndex] = tris[sourceIndex];
			triArray[outIndex].partitionId = partitionId;
		}
		partitionId = ++collGlob.partitionCount;
	}
	collGlob.partitionCount--;

	end = I_FloatTime();
	s_writeTrisTime += end - start;
}

static void BuildTriPartitions( void )
{
	AssignTriPartitionIds();
	SortTrisByPartitionId();
	ForEachTriPartition( SortTrisByMaterial );

	s_writeTrisTime = 0.0;
	s_clusterTime = 0.0;
	s_meshBuildTime = 0.0;
	g_validationTimer.Reset();
	g_hullNormalTimer.Reset();
	g_intersectTriTimer.Reset();
	g_hullTimer.Reset();
	g_welderTimer.Reset();

	ForEachTriPartition( DecomposeTriPartition );
	ForEachTriPartition( FinishTriPartition );
}

void FilterCollisionSurfsIntoTree( entity_t *entity, tree_t *tree )
{
	if ( !entity_num )
		printf( "\nbuilding curve/terrain collision...\n" );
	BeginCollision();
	AddCollisionSurfaces( entity );
	if ( collGlob.triCount != collGlob.firstTri )
	{
		BuildTriPartitions();
		FilterPartitionsIntoTree( tree->headnode );
		BuildCollideBoxes_r( tree->headnode );
		EmitCollision();
	}
}
