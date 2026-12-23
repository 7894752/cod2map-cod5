#include <queue>
#include "collision_mesh.h"
#include "collision_decompose.h"

extern "C"
{
#include "../third_party/qhull-2002.1/qhull_a.h"
#include "../third_party/qhull-2002.1/io.h"
}

char g_qhullOptions[256];
unsigned int g_maxClusterTriangles;

int operator==( const MeshKey &a, const MeshKey &b )
{
	return a.contents == b.contents && a.surfaceFlags == b.surfaceFlags;
}

// Reconstruction (not original source).
static const bool s_traceOverlaps = false;

bool CollisionMesh::TriangleOverlaps( const Vec3 &mins, const Vec3 &maxs, const MeshTriangle *tri )
{
	if ( s_traceOverlaps )
	{
		printf( "TriangleOverlaps: cluster %i\n", tri->m_cluster );
	}
	if ( mins.x > tri->m_maxs.x )
	{
		return false;
	}
	if ( mins.y > tri->m_maxs.y )
	{
		return false;
	}
	if ( mins.z > tri->m_maxs.z )
	{
		return false;
	}
	if ( maxs.x < tri->m_mins.x )
	{
		return false;
	}
	if ( maxs.y < tri->m_mins.y )
	{
		return false;
	}
	if ( maxs.z < tri->m_mins.z )
	{
		return false;
	}
	return true;
}

#define SIGN( x )	( ( x ) < 0.0f ? -1 : ( x ) > 0.0f ? 1 : 0 )

bool SegmentIntersectsTriangle( const Vec3 &a, const Vec3 &b, const Vec3 &c, const Vec3 &normal, const Vec3 &start, const Vec3 &end )
{
	const float epsilon = 0.001f;
	const float negEpsilon = -epsilon;
	const float epsilonSq = 0.001f * 0.001f;
	if ( LengthSq( start - a ) < epsilonSq || LengthSq( end - a ) < epsilonSq
		|| LengthSq( start - b ) < epsilonSq || LengthSq( end - b ) < epsilonSq
		|| LengthSq( start - c ) < epsilonSq || LengthSq( end - c ) < epsilonSq )
	{
		return false;
	}

	Vec3 toStart = start - a;
	Vec3 toEnd = end - a;
	float startDist = Dot( toStart, normal );
	float endDist = Dot( toEnd, normal );
	double startSq = startDist * startDist;
	double endSq = endDist * endDist;
	float startTolerance = LengthSq( toStart ) * epsilonSq;
	float endTolerance = LengthSq( toEnd ) * epsilonSq;
	if ( startSq < startTolerance || endSq < endTolerance || SIGN( startDist ) == SIGN( endDist ) )
	{
		return false;
	}

	Vec3 point = end * ( startDist / ( startDist - endDist ) ) - start * ( endDist / ( startDist - endDist ) );
	Vec3 toB = point - b;
	Vec3 toC = point - c;
	Vec3 edgeCB = c - b;
	Vec3 edgeCA = c - a;
	float size = ( Length( toC ) + Length( toB ) + Length( edgeCB ) + Length( edgeCA ) ) * 0.25f;

	Vec3 edgeNormal0;
	edgeNormal0 = Cross( normal, a - c );
	float side0 = Dot( point - c, edgeNormal0 );
	Vec3 edgeNormal1;
	edgeNormal1 = Cross( normal, c - b );
	float side1 = Dot( point - b, edgeNormal1 );
	float negTol = size * negEpsilon;
	if ( side0 > negTol )
	{
		float posTol = size * epsilon;
		if ( side1 < posTol )
		{
			return false;
		}
	}
	float posTol = size * epsilon;
	if ( side0 < posTol && side1 > negTol )
	{
		return false;
	}
	Vec3 edgeNormal2;
	edgeNormal2 = Cross( normal, b - a );
	float side2 = Dot( point - a, edgeNormal2 );
	if ( side0 > negTol && side2 < posTol )
	{
		return false;
	}
	if ( side0 < posTol && side2 > negTol )
	{
		return false;
	}
	return true;
}

bool TrianglesIntersect( const Vec3 &a0, const Vec3 &a1, const Vec3 &a2, const Vec3 &normalA, const Vec3 &b0, const Vec3 &b1, const Vec3 &b2, const Vec3 &normalB )
{
	float mins;
	float maxs;
	mins = min( min( a0.x, a1.x ), a2.x );
	maxs = max( max( b0.x, b1.x ), b2.x );
	if ( mins > maxs )
	{
		return false;
	}
	mins = min( min( a0.y, a1.y ), a2.y );
	maxs = max( max( b0.y, b1.y ), b2.y );
	if ( mins > maxs )
	{
		return false;
	}
	mins = min( min( a0.z, a1.z ), a2.z );
	maxs = max( max( b0.z, b1.z ), b2.z );
	if ( mins > maxs )
	{
		return false;
	}
	maxs = max( max( a0.x, a1.x ), a2.x );
	mins = min( min( b0.x, b1.x ), b2.x );
	if ( mins > maxs )
	{
		return false;
	}
	maxs = max( max( a0.y, a1.y ), a2.y );
	mins = min( min( b0.y, b1.y ), b2.y );
	if ( mins > maxs )
	{
		return false;
	}
	maxs = max( max( a0.z, a1.z ), a2.z );
	mins = min( min( b0.z, b1.z ), b2.z );
	if ( mins > maxs )
	{
		return false;
	}

	if ( SegmentIntersectsTriangle( a0, a1, a2, normalA, b0, b1 ) )
	{
		return true;
	}
	if ( SegmentIntersectsTriangle( a0, a1, a2, normalA, b0, b2 ) )
	{
		return true;
	}
	if ( SegmentIntersectsTriangle( a0, a1, a2, normalA, b2, b1 ) )
	{
		return true;
	}
	if ( SegmentIntersectsTriangle( b0, b1, b2, normalB, a0, a1 ) )
	{
		return true;
	}
	if ( SegmentIntersectsTriangle( b0, b1, b2, normalB, a0, a2 ) )
	{
		return true;
	}
	if ( SegmentIntersectsTriangle( b0, b1, b2, normalB, a2, a1 ) )
	{
		return true;
	}
	if ( SegmentIntersectsTriangle( b0, b1, b2, normalB, a0, Vec3( a1.x + a2.x, a1.y + a2.y, a1.z + a2.z ) * 0.5f ) )
	{
		return true;
	}
	if ( SegmentIntersectsTriangle( b0, b1, b2, normalB, a1, Vec3( a2.x + a0.x, a2.y + a0.y, a2.z + a0.z ) * 0.5f ) )
	{
		return true;
	}
	if ( SegmentIntersectsTriangle( b0, b1, b2, normalB, a2, Vec3( a0.x + a1.x, a0.y + a1.y, a0.z + a1.z ) * 0.5f ) )
	{
		return true;
	}
	if ( SegmentIntersectsTriangle( a0, a1, a2, normalA, b0, Vec3( b1.x + b2.x, b1.y + b2.y, b1.z + b2.z ) * 0.5f ) )
	{
		return true;
	}
	if ( SegmentIntersectsTriangle( a0, a1, a2, normalA, b1, Vec3( b2.x + b0.x, b2.y + b0.y, b2.z + b0.z ) * 0.5f ) )
	{
		return true;
	}
	if ( SegmentIntersectsTriangle( a0, a1, a2, normalA, b2, Vec3( b0.x + b1.x, b0.y + b1.y, b0.z + b1.z ) * 0.5f ) )
	{
		return true;
	}
	return false;
}



static float g_degenerateFaceSq = 0.01f * 0.01f;
static float g_triVertexEpsilonSq = 0.005f * 0.005f;
static float g_hullVertexEpsilonSq = 0.005f * 0.005f;

ConvexCluster::ConvexCluster( CollisionMesh &mesh, int index )
	: m_mesh( mesh ), m_index( index ), m_mins( FLT_MAX ), m_maxs( -FLT_MAX ), m_maxSize( 510.0f, 510.0f, 250.0f )
{
	if ( m_mesh.m_scaled )
	{
		for ( int i = 0; i < 3; ++i )
		{
			m_maxSize[i] *= m_mesh.m_scale[i];
		}
	}
}

bool ConvexCluster::HasConvexNeighbor( const MeshTriangle *tri ) const
{
	for ( int i = 0; i < 3; ++i )
	{
		MeshEdge *edge = tri->m_edge[i];
		if ( edge->m_convex )
		{
			MeshTriangle *other = edge->m_tri[edge->m_tri[0] == tri];
			if ( other && other->m_cluster == m_index )
			{
				return true;
			}
		}
	}
	return false;
}

void ConvexCluster::UnscaleHull()
{
	if ( m_mesh.m_scaled )
	{
		for ( unsigned int i = 0; i < m_hullVerts.size(); ++i )
		{
			Vec3 &point = m_hullVerts[i];
			point.x = ( point.x - m_mesh.m_scaleMins.x ) / m_mesh.m_scale.x + m_mesh.m_mins.x;
			point.y = ( point.y - m_mesh.m_scaleMins.y ) / m_mesh.m_scale.y + m_mesh.m_mins.y;
			point.z = ( point.z - m_mesh.m_scaleMins.z ) / m_mesh.m_scale.z + m_mesh.m_mins.z;
		}
	}
}

bool ConvexCluster::IsConcave( const MeshTriangle *tri ) const
{
	unsigned int numTris = m_tris.size();
	for ( unsigned int i = 0; i < numTris; ++i )
	{
		const MeshTriangle *other = m_tris[i];
		if ( !tri->HasSharedEdge( other ) )
		{
			for ( int j = 0; j < 3; ++j )
			{
				Vec3 point;
				Vec3 base;
				point = *other->m_vert[j];
				base = *tri->m_vert[0];
				Vec3 delta = point - base;
				float dist = tri->m_normal.x * delta.x + tri->m_normal.y * delta.y + tri->m_normal.z * delta.z;
				float epsilon = Length( delta ) * 0.05f;
				if ( dist > epsilon )
				{
					return true;
				}
				point = *tri->m_vert[j];
				base = *other->m_vert[0];
				delta = point - base;
				dist = other->m_normal.x * delta.x + other->m_normal.y * delta.y + other->m_normal.z * delta.z;
				epsilon = Length( delta ) * 0.05f;
				if ( dist > epsilon )
				{
					return true;
				}
			}
		}
	}
	return false;
}

bool ConvexCluster::IsFlat() const
{
	const float epsilon = 0.001f;
	static float s_epsilon = epsilon * epsilon;

	unsigned int numTris = m_tris.size();
	if ( numTris == 1 )
	{
		return true;
	}

	Vec3 point = *m_tris[0]->m_vert[0];
	Vec3 normal = m_tris[0]->m_normal;
	for ( unsigned int i = 0; i < numTris; ++i )
	{
		const MeshTriangle *tri = m_tris[i];
		for ( int j = 0; j < 3; ++j )
		{
			Vec3 vert;
			vert = *tri->m_vert[j];
			Vec3 delta = vert - point;
			float dist = Dot( delta, normal );
			float lengthSq = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
			float threshold = lengthSq * s_epsilon;
			if ( dist * dist > threshold )
			{
				return false;
			}
		}
	}
	return true;
}

int ConvexCluster::BuildHull()
{
	g_hullTimer.Start();

	bool flat = IsFlat();
	std::set<int> points;
	unsigned int numTris = m_tris.size();
	for ( unsigned int i = 0; i < numTris; ++i )
	{
		const MeshTriangle *tri = m_tris[i];
		points.insert( (int)tri->m_vert[0] );
		points.insert( (int)tri->m_vert[1] );
		points.insert( (int)tri->m_vert[2] );
	}

	int numPoints = points.size();
	if ( flat )
	{
		++numPoints;
	}
	coordT *coords = new coordT[numPoints * 3];
	coordT *out = coords;
	Vec3 center( 0.0f, 0.0f, 0.0f );
	for ( std::set<int>::const_iterator it = points.begin(); it != points.end(); ++it )
	{
		const Vec3 *point = (const Vec3 *)*it;
		*out++ = point->x;
		*out++ = point->y;
		*out++ = point->z;
		center += *point;
	}
	center /= (float)points.size();

	if ( flat )
	{
		const MeshTriangle *tri = m_tris[0];
		Vec3 normal = tri->m_normal;
		float offset = min( tri->m_edge[0]->m_length, min( tri->m_edge[1]->m_length, tri->m_edge[2]->m_length ) ) * 0.1;
		offset = offset > 1.0f ? 1.0f : offset;
		Vec3 point = center - normal * offset;
		*out++ = point.x;
		*out++ = point.y;
		*out++ = point.z;
	}

	boolT ismalloc = False;
	qh_init_A( stdin, stdout, stderr, 0, NULL );
	int exitcode = setjmp( qh errexit );
	if ( exitcode )
	{
		qh_init_A( stdin, stdout, stderr, 0, NULL );
		static char s_hullError[256];

		sprintf( s_hullError, "QHull fail to create the convex hull" );
		g_hullTimer.Stop();
		return 1;
	}
	qh_initflags( g_qhullOptions );
	qh_init_B( coords, numPoints, 3, ismalloc );
	qh_qhull();
	qh_check_output();

	m_hullVerts.clear();
	m_hullIndices.clear();
	m_facePoints.clear();
	m_hullVerts.resize( qh num_points );
	m_vertexRemap.resize( qh num_points );
	for ( int i = 0; i < qh num_points; ++i )
	{
		m_vertexRemap[i] = -1;
	}

	vertexT *vertex, **vertexp;
	FORALLvertices
	{
		int id = qh_pointid( vertex->point );
		if ( id >= 0 )
		{
			m_hullVerts[id] = Vec3( (float)vertex->point[0], (float)vertex->point[1], (float)vertex->point[2] );
			m_vertexRemap[id] = 0;
		}
	}

	facetT *facet;
	FORALLfacets
	{
		setT *vertices = qh_facet3vertex( facet );
		int count = 0;
		FOREACHvertex_( vertices )
		{
			m_facePoints.push_back( qh_pointid( vertex->point ) );
			if ( ++count == 3 )
			{
				break;
			}
		}
	}

	qh_triangulate();

	FORALLfacets
	{
		setT *vertices = qh_facet3vertex( facet );
		FOREACHvertex_( vertices )
		{
			m_hullIndices.push_back( qh_pointid( vertex->point ) );
		}
	}

	delete[] coords;
	qh NOerrexit = True;
	qh_freeqhull( !qh_ALL );
	int curlong, totlong;
	qh_memfreeshort( &curlong, &totlong );
	g_hullTimer.Stop();
	return 0;
}

bool ConvexCluster::IsHullInvalid() const
{
	g_validationTimer.Start();

	unsigned int numFaces = m_hullIndices.size() / 3;
	Vec3 mins( FLT_MAX );
	Vec3 maxs( -FLT_MAX, -FLT_MAX, -FLT_MAX );
	std::vector<Vec3> normals;
	normals.resize( numFaces );

	g_hullNormalTimer.Start();
	for ( unsigned int i = 0; i < numFaces; ++i )
	{
		Vec3 v0 = m_hullVerts[m_hullIndices[i * 3]];
		Vec3 v1 = m_hullVerts[m_hullIndices[i * 3 + 1]];
		Vec3 v2 = m_hullVerts[m_hullIndices[i * 3 + 2]];
		mins = VectorMin( VectorMin( v0, v1 ), VectorMin( v2, mins ) );
		maxs = VectorMax( VectorMax( v0, v1 ), VectorMax( v2, maxs ) );
		normals[i] = Cross( v2 - v0, v1 - v0 );
		const Vec3 &n = normals[i];
		float length = Length( n );
		if ( length > 0.0f )
		{
			normals[i] /= length;
		}
	}
	g_hullNormalTimer.Stop();

	std::vector<unsigned int> candidates;
	m_mesh.QueryTriangles( candidates, mins, maxs );

	int numCandidates = candidates.size();
	for ( int i = 0; i < numCandidates; ++i )
	{
		MeshTriangle *tri = m_mesh.m_sorted[candidates[i]];
		if ( tri->m_cluster == m_index )
		{
			continue;
		}

		Vec3 gap = VectorMax( mins - tri->m_maxs, tri->m_mins - maxs );
		if ( gap.x >= 0.0f || gap.y >= 0.0f || gap.z >= 0.0f )
		{
			continue;
		}

		const Vec3 *points[4] = { tri->m_vert[0], tri->m_vert[1], tri->m_vert[2], &tri->m_center };
		unsigned int edgeIndex;
		for ( edgeIndex = 0; edgeIndex < 3; ++edgeIndex )
		{
			MeshEdge *edge = tri->m_edge[edgeIndex];
			MeshTriangle *other = edge->m_tri[edge->m_tri[0] == tri];
			if ( other && other->m_cluster == m_index && edge->m_convex )
			{
				edgeIndex = 4;
			}
		}
		if ( edgeIndex == 5 )
		{
			continue;
		}

		for ( unsigned int pointIndex = 0; pointIndex < 4; ++pointIndex )
		{
			unsigned int face;
			for ( face = 0; face < numFaces; ++face )
			{
				Vec3 normal = normals[face];
				if ( points[pointIndex] )
				{
					Vec3 delta;
					Vec3 vert = m_hullVerts[m_hullIndices[face * 3]];
					delta = *points[pointIndex] - vert;
					float length = Length( delta );
					if ( length > 0.001 )
					{
						float dist = Dot( normal, delta );
						float tolerance = length * -0.005f;
						if ( dist > tolerance )
						{
							break;
						}
					}
					else
					{
						break;
					}
				}
			}
			if ( face == numFaces )
			{
				g_validationTimer.Stop();
				return true;
			}
		}

		g_intersectTriTimer.Start();
		const Vec3 &triNormal = tri->m_normal;
		for ( unsigned int face = 0; face < numFaces; ++face )
		{
			Vec3 v0 = m_hullVerts[m_hullIndices[face * 3]];
			Vec3 v1 = m_hullVerts[m_hullIndices[face * 3 + 1]];
			Vec3 v2 = m_hullVerts[m_hullIndices[face * 3 + 2]];
			Vec3 normal = normals[face];
			if ( TrianglesIntersect( *points[0], *points[1], *points[2], triNormal, v0, v1, v2, normal ) )
			{
				g_validationTimer.Stop();
				g_intersectTriTimer.Stop();
				return true;
			}
		}
		g_intersectTriTimer.Stop();
	}

	g_validationTimer.Stop();
	return false;
}

void ConvexCluster::Finish()
{
	int numFaces = m_hullIndices.size() / 3;
	int numVerts = m_hullVerts.size();
	std::set<int> triVerts;
	std::vector<Vec3> verts;
	unsigned int numTris = m_tris.size();
	for ( unsigned int i = 0; i < numTris; ++i )
	{
		const MeshTriangle *tri = m_tris[i];
		triVerts.insert( (int)tri->m_vert[0] );
		triVerts.insert( (int)tri->m_vert[1] );
		triVerts.insert( (int)tri->m_vert[2] );
	}
	for ( std::set<int>::const_iterator it = triVerts.begin(); it != triVerts.end(); ++it )
	{
		Vec3 point = *(const Vec3 *)*it;
		for ( int j = 0; j < numVerts; ++j )
		{
			if ( m_vertexRemap[j] == 0 )
			{
				Vec3 vert = m_hullVerts[j];
				Vec3 delta = point - vert;
				if ( LengthSq( delta ) < g_hullVertexEpsilonSq )
				{
					verts.push_back( point );
					break;
				}
			}
		}
	}

	std::map<int, int> remap;
	int numNewVerts = verts.size();
	for ( int i = 0; i < numVerts; ++i )
	{
		if ( m_vertexRemap[i] == 0 )
		{
			Vec3 point = m_hullVerts[i];
			int j;
			for ( j = 0; j < numNewVerts; ++j )
			{
				Vec3 delta;
				Vec3 other = verts[j];
				delta = other - point;
				if ( LengthSq( delta ) < g_triVertexEpsilonSq )
				{
					remap[i] = j;
					break;
				}
			}
			if ( j == numNewVerts )
			{
				verts.push_back( point );
				remap[i] = numNewVerts++;
			}
		}
	}

	m_hullVerts.resize( numNewVerts );
	for ( int i = 0; i < numNewVerts; ++i )
	{
		m_hullVerts[i] = verts[i];
	}

	for ( int i = 0; i < numFaces; ++i )
	{
		int index0 = remap[m_hullIndices[i * 3]];
		int index1 = remap[m_hullIndices[i * 3 + 1]];
		int index2 = remap[m_hullIndices[i * 3 + 2]];
		m_hullIndices[i * 3] = index0;
		m_hullIndices[i * 3 + 1] = index1;
		m_hullIndices[i * 3 + 2] = index2;
		Vec3 v0 = m_hullVerts[m_hullIndices[i * 3]];
		Vec3 v1 = m_hullVerts[m_hullIndices[i * 3 + 1]];
		Vec3 v2 = m_hullVerts[m_hullIndices[i * 3 + 2]];
		Vec3 normal = Cross( v2 - v0, v1 - v0 );
		if ( LengthSq( normal ) < g_degenerateFaceSq )
		{
			--numFaces;
			if ( i < numFaces )
			{
				m_hullIndices[i * 3] = m_hullIndices[numFaces * 3];
				m_hullIndices[i * 3 + 1] = m_hullIndices[numFaces * 3 + 1];
				m_hullIndices[i * 3 + 2] = m_hullIndices[numFaces * 3 + 2];
				--i;
			}
			m_hullIndices.pop_back();
			m_hullIndices.pop_back();
			m_hullIndices.pop_back();
		}
	}
}

void ConvexCluster::Grow()
{
	const MeshTriangle *tri = m_queue.front();
	m_queue.pop();
	for ( unsigned int i = 0; i < 3; ++i )
	{
		MeshEdge *edge = tri->m_edge[i];
		MeshTriangle *neighbor = edge->m_tri[edge->m_tri[0] == tri];
		if ( neighbor && neighbor->m_cluster == -1 && !HasConvexNeighbor( neighbor ) && !IsConcave( neighbor ) )
		{
			m_tris.push_back( neighbor );
			neighbor->m_cluster = m_index;
			BuildHull();
			if ( IsHullInvalid() )
			{
				m_tris.pop_back();
				neighbor->m_cluster = -1;
				BuildHull();
			}
			else
			{
				m_mins = VectorMin( VectorMin( m_mins, *neighbor->m_vert[0] ), VectorMin( *neighbor->m_vert[1], *neighbor->m_vert[2] ) );
				m_maxs = VectorMax( VectorMax( m_maxs, *neighbor->m_vert[0] ), VectorMax( *neighbor->m_vert[1], *neighbor->m_vert[2] ) );
				m_queue.push( neighbor );
				if ( m_tris.size() >= g_maxClusterTriangles )
				{
					return;
				}
			}
		}
	}
}

void AddHullMeshes( const std::vector<std::vector<Vec3> > &hulls, const std::vector<MeshKey> &keys, bool scale, std::vector<CollisionMesh> &meshes )
{
	unsigned int numHulls = hulls.size();
	for ( unsigned int i = 0; i < numHulls; ++i )
	{
		const std::vector<Vec3> &hull = hulls[i];
		const MeshKey &key = keys[i];
		unsigned int meshIndex;
		for ( meshIndex = 0; meshIndex < meshes.size(); ++meshIndex )
		{
			CollisionMesh &mesh = meshes[meshIndex];
			if ( mesh.m_key == key )
			{
				for ( unsigned int j = 0; j < hull.size(); ++j )
				{
					mesh.m_verts.push_back( hull[j] );
				}
				break;
			}
		}

		if ( meshIndex == meshes.size() )
		{
			meshes.push_back( CollisionMesh() );
			CollisionMesh &mesh = meshes.back();
			mesh.m_key = key;
			mesh.m_verts.resize( hull.size() );
			std::copy( hull.begin(), hull.end(), mesh.m_verts.begin() );
		}
	}

	for ( unsigned int i = 0; i < meshes.size(); ++i )
	{
		meshes[i].Build( scale, NULL );
	}
}

int Decompose( std::vector<CollisionMesh> &meshes, int mode, std::vector<ConvexCluster> &clusters, const char *options, unsigned int maxTriangles )
{
	clusters.reserve( 0x2800 );
	sprintf( g_qhullOptions, "%s", options );
	g_maxClusterTriangles = maxTriangles;

	if ( mode == 1 )
	{
		CollisionMesh &mesh = *meshes.begin();
		clusters.push_back( ConvexCluster( mesh, 0 ) );
		ConvexCluster &cluster = clusters.back();
		for ( std::vector<MeshTriangle>::iterator tri = mesh.m_tris.begin(); tri != mesh.m_tris.end(); ++tri )
		{
			MeshTriangle &triangle = *tri;
			triangle.m_cluster = 0;
			cluster.m_tris.push_back( &triangle );
			cluster.m_mins = VectorMin( VectorMin( cluster.m_mins, *triangle.m_vert[0] ), VectorMin( *triangle.m_vert[1], *triangle.m_vert[2] ) );
			cluster.m_maxs = VectorMax( VectorMax( cluster.m_maxs, *triangle.m_vert[0] ), VectorMax( *triangle.m_vert[1], *triangle.m_vert[2] ) );
		}
		cluster.BuildHull();
		cluster.UnscaleHull();
		mesh.Unscale();
	}
	else
	{
		int clusterIndex = 0;
		for ( std::vector<CollisionMesh>::iterator it = meshes.begin(); it != meshes.end(); ++it )
		{
			CollisionMesh &mesh = *it;
			for ( ;; )
			{
				if ( !clusters.empty() && !clusters.back().m_queue.empty() && clusters.back().m_tris.size() < g_maxClusterTriangles )
				{
					clusters.back().Grow();
					continue;
				}

				std::vector<MeshTriangle>::iterator tri;
				for ( tri = mesh.m_tris.begin(); tri != mesh.m_tris.end(); ++tri )
				{
					if ( ( *tri ).m_cluster == -1 )
					{
						MeshTriangle &triangle = *tri;
						triangle.m_cluster = clusterIndex;
						clusters.push_back( ConvexCluster( mesh, clusterIndex ) );
						ConvexCluster &cluster = clusters.back();
						cluster.m_tris.push_back( &triangle );
						cluster.BuildHull();
						cluster.m_mins = VectorMin( VectorMin( cluster.m_mins, *triangle.m_vert[0] ), VectorMin( *triangle.m_vert[1], *triangle.m_vert[2] ) );
						cluster.m_maxs = VectorMax( VectorMax( cluster.m_maxs, *triangle.m_vert[0] ), VectorMax( *triangle.m_vert[1], *triangle.m_vert[2] ) );
						cluster.m_queue.push( &triangle );
						cluster.Grow();
						++clusterIndex;
						break;
					}
				}
				if ( tri == mesh.m_tris.end() )
				{
					break;
				}
			}
		}

		for ( unsigned int i = 0; i < clusters.size(); )
		{
			clusters[i++].UnscaleHull();
		}
		for ( unsigned int i = 0; i < meshes.size(); )
		{
			meshes[i++].Unscale();
		}
		for ( unsigned int i = 0; i < clusters.size(); ++i )
		{
			clusters[i].Finish();
		}
	}
	return 0;
}
